#pragma once
#include "lexer.h"
#include "ast.h"
#include <map>
#include <set>
#include <vector>
#include <string>
#include <memory>

struct SchemaRule {
    std::string fullKey;
    std::string expectedType; // int, double, bool, string, list
    bool required = false;
    bool hasRange = false;
    double minVal = 0.0;
    double maxVal = 0.0;
};

class IniDocument {
public:
    struct Entry {
        std::string key;
        std::string rawValue;
        std::size_t line = 0;
        std::unique_ptr<IniValueNode> node;
    };

    struct Section {
        std::string name;
        std::vector<Entry> entries;
    };

    void parse(const std::string& text);
    const std::vector<std::string>& warnings() const noexcept { return warnings_; }

    std::string getString(const std::string& fullKey) const;
    long long getInt(const std::string& fullKey) const;
    double getDouble(const std::string& fullKey) const;
    bool getBool(const std::string& fullKey) const;
    std::vector<std::string> getList(const std::string& fullKey) const;

    std::vector<std::string> validateSchema(const std::vector<SchemaRule>& rules) const;
    void printAst(std::ostream& os) const;
    bool saveToFile(const std::string& path) const;

private:
    std::vector<Section> sections_;
    std::vector<std::string> warnings_;

    const Entry* findEntry(const std::string& fullKey) const;
    std::string resolveValue(const std::string& fullKey, std::set<std::string>& visiting, int depth) const;
    std::string expandText(const std::string& text, std::set<std::string>& visiting, int depth) const;
    static std::unique_ptr<IniValueNode> buildNode(const std::string& resolved);
};
