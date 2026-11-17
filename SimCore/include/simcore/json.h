// Minimal JSON parser for SimCore. Plain C++20, no dependencies.
//
// Only what the module loader needs: objects (order preserved), arrays, strings,
// numbers (stored as double), booleans and null. Lookups on the wrong type or a
// missing key return a shared null Value, so chains like
//     doc["provides"]["resources"][0].str()
// never throw. Parsing reports the first error with line/column instead.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace sim::json {

enum class Type { Null, Bool, Number, String, Array, Object };

class Value {
public:
    using Member = std::pair<std::string, Value>;

    Value() = default;
    static Value makeBool(bool b);
    static Value makeNumber(double n);
    static Value makeString(std::string s);
    static Value makeArray();
    static Value makeObject();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    // Typed reads with a fallback for the wrong type / null.
    bool boolean(bool def = false) const { return type_ == Type::Bool ? b_ : def; }
    double number(double def = 0.0) const { return type_ == Type::Number ? num_ : def; }
    long long integer(long long def = 0) const;
    const std::string& str(const std::string& def = kEmpty) const {
        return type_ == Type::String ? str_ : def;
    }

    // Object access.
    bool has(const std::string& key) const;
    const Value& operator[](const std::string& key) const;   // missing -> null
    const std::vector<Member>& members() const { return obj_; }  // in file order

    // Array access.
    size_t size() const { return type_ == Type::Array ? arr_.size() : 0; }
    const Value& operator[](size_t i) const;                 // out of range -> null
    const std::vector<Value>& elements() const { return arr_; }

    // Builders (used by the parser and by tests).
    void push(Value v) { arr_.push_back(std::move(v)); }
    void set(std::string key, Value v);

    static const Value& null() { return kNull; }

private:
    Type type_ = Type::Null;
    bool b_ = false;
    double num_ = 0.0;
    std::string str_;
    std::vector<Value> arr_;
    std::vector<Member> obj_;

    static const Value kNull;
    static const std::string kEmpty;
};

// Parse `text`. On success returns the root Value and leaves `error` empty.
// On failure returns a null Value and fills `error` with a message incl. line/column.
Value parse(const std::string& text, std::string& error);

}  // namespace sim::json
