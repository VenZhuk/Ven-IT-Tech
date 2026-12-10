#pragma once
#include <string>
#include <vector>
#include <stdexcept>
#include <cstddef>

class IniParseError : public std::runtime_error {
public:
    IniParseError(const std::string& msg, std::size_t line, std::size_t col)
        : std::runtime_error(msg + " (рядок " + std::to_string(line) + ", позиція " + std::to_string(col) + ")"),
          line_(line), col_(col) {}
    std::size_t line() const noexcept { return line_; }
    std::size_t col() const noexcept { return col_; }
private:
    std::size_t line_;
    std::size_t col_;
};

struct IniToken {
    enum class Type { Section, KeyValue, End } type;
    std::string section;
    std::string key;
    std::string rawValue;
    std::size_t line = 1;
    std::size_t col = 1;
};

std::vector<IniToken> tokenizeIni(const std::string& text);
