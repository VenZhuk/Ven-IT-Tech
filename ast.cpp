#include "ast.h"
#include <ostream>
#include <sstream>

void IniStringNode::printTree(std::ostream& os, int indent) const {
    os << std::string(static_cast<std::size_t>(indent), ' ') << "String(\"" << val_ << "\")\n";
}

void IniIntNode::printTree(std::ostream& os, int indent) const {
    os << std::string(static_cast<std::size_t>(indent), ' ') << "Int(" << val_ << ")\n";
}

std::string IniDoubleNode::asString() const {
    std::ostringstream oss;
    oss << val_;
    return oss.str();
}

void IniDoubleNode::printTree(std::ostream& os, int indent) const {
    os << std::string(static_cast<std::size_t>(indent), ' ') << "Double(" << val_ << ")\n";
}

void IniBoolNode::printTree(std::ostream& os, int indent) const {
    os << std::string(static_cast<std::size_t>(indent), ' ') << "Bool(" << (val_ ? "true" : "false") << ")\n";
}

std::string IniListNode::asString() const {
    std::string res;
    for (std::size_t i = 0; i < items_.size(); ++i)
        res += items_[i] + (i + 1 < items_.size() ? ", " : "");
    return res;
}

void IniListNode::printTree(std::ostream& os, int indent) const {
    os << std::string(static_cast<std::size_t>(indent), ' ') << "List[" << asString() << "]\n";
}
