#include "lexer.h"
#include "menu_utils.h"
#include <sstream>

std::vector<IniToken> tokenizeIni(const std::string& text) {
    std::vector<IniToken> tokens;
    std::istringstream iss(text);
    std::string line;
    std::size_t lineNo = 0;

    while (std::getline(iss, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();

        // Підтримка багаторядкових значень через '\' в кінці рядка
        std::size_t startLine = lineNo;
        while (!line.empty() && line.back() == '\\') {
            line.pop_back();
            std::string nextLine;
            if (std::getline(iss, nextLine)) {
                ++lineNo;
                if (!nextLine.empty() && nextLine.back() == '\r') nextLine.pop_back();
                line += trim(nextLine);
            } else {
                break;
            }
        }

        std::string t = trim(line);
        if (t.empty() || t[0] == ';' || t[0] == '#') continue;

        if (t.front() == '[') {
            std::size_t closePos = t.find(']');
            if (closePos == std::string::npos) {
                throw IniParseError("Незакрита квадратна дужка секції", startLine, utf8Length(t));
            }
            std::string secName = trim(t.substr(1, closePos - 1));
            if (secName.empty()) {
                throw IniParseError("Порожня назва секції", startLine, 2);
            }
            std::string tail = trim(t.substr(closePos + 1));
            if (!tail.empty() && tail[0] != ';' && tail[0] != '#') {
                throw IniParseError("Зайві символи після заголовка секції", startLine, utf8Length(t.substr(0, closePos + 1)) + 1);
            }
            tokens.push_back({IniToken::Type::Section, secName, "", "", startLine, 1});
            continue;
        }

        std::size_t eq = t.find('=');
        if (eq == std::string::npos) {
            throw IniParseError("Очікується '=' у парі ключ = значення", startLine, 1);
        }
        std::string key = trim(t.substr(0, eq));
        if (key.empty()) {
            throw IniParseError("Порожнє ім'я ключа", startLine, 1);
        }
        std::string val = t.substr(eq + 1);
        // Видалення вбудованого коментаря поза лапками
        bool inQuotes = false;
        for (std::size_t i = 0; i < val.size(); ++i) {
            if (val[i] == '"') inQuotes = !inQuotes;
            else if (!inQuotes && (val[i] == ';' || val[i] == '#')) {
                val = val.substr(0, i);
                break;
            }
        }
        val = trim(val);
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"') {
            val = val.substr(1, val.size() - 2);
        }
        tokens.push_back({IniToken::Type::KeyValue, "", key, val, startLine, utf8Length(t.substr(0, eq)) + 1});
    }

    tokens.push_back({IniToken::Type::End, "", "", "", lineNo + 1, 1});
    return tokens;
}
