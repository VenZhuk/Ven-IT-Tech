#pragma once
#include <string>
#include <vector>
#include <memory>

/// Абстрактний вузол значення INI
class IniValueNode {
public:
    virtual ~IniValueNode() = default;
    virtual std::string typeName() const = 0;
    virtual std::string asString() const = 0;
    virtual void printTree(std::ostream& os, int indent = 0) const = 0;
};

class IniStringNode : public IniValueNode {
public:
    explicit IniStringNode(std::string v) : val_(std::move(v)) {}
    std::string typeName() const override { return "string"; }
    std::string asString() const override { return val_; }
    void printTree(std::ostream& os, int indent) const override;
private:
    std::string val_;
};

class IniIntNode : public IniValueNode {
public:
    explicit IniIntNode(long long v) : val_(v) {}
    long long value() const noexcept { return val_; }
    std::string typeName() const override { return "int"; }
    std::string asString() const override { return std::to_string(val_); }
    void printTree(std::ostream& os, int indent) const override;
private:
    long long val_;
};

class IniDoubleNode : public IniValueNode {
public:
    explicit IniDoubleNode(double v) : val_(v) {}
    double value() const noexcept { return val_; }
    std::string typeName() const override { return "double"; }
    std::string asString() const override;
    void printTree(std::ostream& os, int indent) const override;
private:
    double val_;
};

class IniBoolNode : public IniValueNode {
public:
    explicit IniBoolNode(bool v) : val_(v) {}
    bool value() const noexcept { return val_; }
    std::string typeName() const override { return "bool"; }
    std::string asString() const override { return val_ ? "true" : "false"; }
    void printTree(std::ostream& os, int indent) const override;
private:
    bool val_;
};

class IniListNode : public IniValueNode {
public:
    explicit IniListNode(std::vector<std::string> items) : items_(std::move(items)) {}
    const std::vector<std::string>& items() const noexcept { return items_; }
    std::string typeName() const override { return "list"; }
    std::string asString() const override;
    void printTree(std::ostream& os, int indent) const override;
private:
    std::vector<std::string> items_;
};
