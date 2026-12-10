#include "parser.h"
#include "menu_utils.h"
#include <fstream>
#include <cctype>

void IniDocument::parse(const std::string& text) {
    sections_.clear();
    warnings_.clear();
    auto tokens = tokenizeIni(text);

    sections_.push_back({"default", {}});
    std::size_t currentSec = 0;

    for (const auto& tok : tokens) {
        if (tok.type == IniToken::Type::End) break;
        if (tok.type == IniToken::Type::Section) {
            bool found = false;
            for (std::size_t i = 0; i < sections_.size(); ++i) {
                if (sections_[i].name == tok.section) {
                    currentSec = i;
                    found = true;
                    break;
                }
            }
            if (!found) {
                sections_.push_back({tok.section, {}});
                currentSec = sections_.size() - 1;
            }
        } else if (tok.type == IniToken::Type::KeyValue) {
            auto& entries = sections_[currentSec].entries;
            bool dup = false;
            for (auto& e : entries) {
                if (e.key == tok.key) {
                    warnings_.push_back("Попередження (рядок " + std::to_string(tok.line) +
                                        "): дублікат ключа '" + tok.key + "' у секції [" +
                                        sections_[currentSec].name + "]");
                    e.rawValue = tok.rawValue;
                    e.line = tok.line;
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                entries.push_back({tok.key, tok.rawValue, tok.line, nullptr});
            }
        }
    }

    // Рекурсивне розгортання підстановок ${секція.ключ} та типізація AST
    for (auto& sec : sections_) {
        for (auto& e : sec.entries) {
            std::string full = sec.name + "." + e.key;
            std::set<std::string> visiting;
            std::string resolved = resolveValue(full, visiting, 0);
            e.node = buildNode(resolved);
        }
    }
}

const IniDocument::Entry* IniDocument::findEntry(const std::string& fullKey) const {
    std::size_t dot = fullKey.find('.');
    std::string secName = (dot == std::string::npos) ? "default" : fullKey.substr(0, dot);
    std::string keyName = (dot == std::string::npos) ? fullKey : fullKey.substr(dot + 1);

    for (const auto& sec : sections_) {
        if (sec.name == secName) {
            for (const auto& e : sec.entries) {
                if (e.key == keyName) return &e;
            }
        }
    }
    return nullptr;
}

std::string IniDocument::resolveValue(const std::string& fullKey, std::set<std::string>& visiting, int depth) const {
    if (depth > 50) throw IniParseError("Перевищено максимальну глибину підстановок (50)", 0, 0);
    if (visiting.count(fullKey)) {
        throw std::runtime_error("циклічна підстановка: " + fullKey);
    }
    const Entry* e = findEntry(fullKey);
    if (!e) throw std::runtime_error("ключ не знайдено: " + fullKey);

    visiting.insert(fullKey);
    std::string res = expandText(e->rawValue, visiting, depth + 1);
    visiting.erase(fullKey);
    return res;
}

std::string IniDocument::expandText(const std::string& text, std::set<std::string>& visiting, int depth) const {
    std::string out;
    std::size_t i = 0;
    while (i < text.size()) {
        if (i + 1 < text.size() && text[i] == '$' && text[i + 1] == '{') {
            std::size_t close = text.find('}', i + 2);
            if (close == std::string::npos) {
                throw IniParseError("Незакрита підстановка '${'", 0, i + 1);
            }
            std::string refKey = trim(text.substr(i + 2, close - (i + 2)));
            out += resolveValue(refKey, visiting, depth);
            i = close + 1;
        } else {
            out.push_back(text[i]);
            ++i;
        }
    }
    return out;
}

std::unique_ptr<IniValueNode> IniDocument::buildNode(const std::string& resolved) {
    std::string low;
    for (unsigned char c : resolved) low.push_back(static_cast<char>(std::tolower(c)));

    if (low == "true" || low == "yes") return std::make_unique<IniBoolNode>(true);
    if (low == "false" || low == "no") return std::make_unique<IniBoolNode>(false);

    if (resolved.find(',') != std::string::npos) {
        auto parts = split(resolved, ',');
        for (auto& p : parts) p = trim(p);
        return std::make_unique<IniListNode>(std::move(parts));
    }

    try {
        std::size_t idx = 0;
        long long iv = std::stoll(resolved, &idx);
        if (idx == resolved.size()) return std::make_unique<IniIntNode>(iv);
    } catch (...) {}

    try {
        std::size_t idx = 0;
        double dv = std::stod(resolved, &idx);
        if (idx == resolved.size()) return std::make_unique<IniDoubleNode>(dv);
    } catch (...) {}

    return std::make_unique<IniStringNode>(resolved);
}

std::string IniDocument::getString(const std::string& fullKey) const {
    const Entry* e = findEntry(fullKey);
    if (!e || !e->node) throw std::runtime_error("ключ не знайдено: " + fullKey);
    return e->node->asString();
}

long long IniDocument::getInt(const std::string& fullKey) const {
    const Entry* e = findEntry(fullKey);
    if (!e || !e->node) throw std::runtime_error("ключ не знайдено: " + fullKey);
    auto* p = dynamic_cast<IniIntNode*>(e->node.get());
    if (!p) throw std::runtime_error("ключ '" + fullKey + "' не має типу int");
    return p->value();
}

double IniDocument::getDouble(const std::string& fullKey) const {
    const Entry* e = findEntry(fullKey);
    if (!e || !e->node) throw std::runtime_error("ключ не знайдено: " + fullKey);
    if (auto* pd = dynamic_cast<IniDoubleNode*>(e->node.get())) return pd->value();
    if (auto* pi = dynamic_cast<IniIntNode*>(e->node.get())) return static_cast<double>(pi->value());
    throw std::runtime_error("ключ '" + fullKey + "' не має числового типу");
}

bool IniDocument::getBool(const std::string& fullKey) const {
    const Entry* e = findEntry(fullKey);
    if (!e || !e->node) throw std::runtime_error("ключ не знайдено: " + fullKey);
    auto* p = dynamic_cast<IniBoolNode*>(e->node.get());
    if (!p) throw std::runtime_error("ключ '" + fullKey + "' не має типу bool");
    return p->value();
}

std::vector<std::string> IniDocument::getList(const std::string& fullKey) const {
    const Entry* e = findEntry(fullKey);
    if (!e || !e->node) throw std::runtime_error("ключ не знайдено: " + fullKey);
    if (auto* p = dynamic_cast<IniListNode*>(e->node.get())) return p->items();
    return {e->node->asString()};
}

std::vector<std::string> IniDocument::validateSchema(const std::vector<SchemaRule>& rules) const {
    std::vector<std::string> errors;
    for (const auto& r : rules) {
        const Entry* e = findEntry(r.fullKey);
        if (!e) {
            if (r.required) errors.push_back("Відсутній обов'язковий ключ: " + r.fullKey);
            continue;
        }
        if (e->node->typeName() != r.expectedType) {
            errors.push_back("Рядок " + std::to_string(e->line) + ": ключ '" + r.fullKey +
                             "' має тип " + e->node->typeName() + ", очікувався " + r.expectedType);
            continue;
        }
        if (r.hasRange && (r.expectedType == "int" || r.expectedType == "double")) {
            double v = (r.expectedType == "int") ? static_cast<double>(getInt(r.fullKey)) : getDouble(r.fullKey);
            if (v < r.minVal || v > r.maxVal) {
                errors.push_back("Рядок " + std::to_string(e->line) + ": ключ '" + r.fullKey +
                                 "' поза діапазоном [" + std::to_string(r.minVal) + ".." + std::to_string(r.maxVal) + "]");
            }
        }
    }
    return errors;
}

void IniDocument::printAst(std::ostream& os) const {
    for (const auto& sec : sections_) {
        if (sec.name == "default" && sec.entries.empty()) continue;
        os << "[" << sec.name << "]\n";
        for (const auto& e : sec.entries) {
            os << "  " << e.key << " (" << e.node->typeName() << ") -> ";
            e.node->printTree(os, 0);
        }
    }
}

bool IniDocument::saveToFile(const std::string& path) const {
    std::ofstream out(path);
    if (!out.is_open()) return false;
    for (const auto& sec : sections_) {
        if (sec.name == "default" && sec.entries.empty()) continue;
        if (sec.name != "default") out << "[" << sec.name << "]\n";
        for (const auto& e : sec.entries) {
            out << e.key << " = " << e.rawValue << "\n";
        }
        out << "\n";
    }
    return true;
}
