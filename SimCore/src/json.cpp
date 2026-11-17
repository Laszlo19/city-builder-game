#include "simcore/json.h"

#include <cmath>

namespace sim::json {

const Value Value::kNull{};
const std::string Value::kEmpty{};

Value Value::makeBool(bool b) {
    Value v;
    v.type_ = Type::Bool;
    v.b_ = b;
    return v;
}
Value Value::makeNumber(double n) {
    Value v;
    v.type_ = Type::Number;
    v.num_ = n;
    return v;
}
Value Value::makeString(std::string s) {
    Value v;
    v.type_ = Type::String;
    v.str_ = std::move(s);
    return v;
}
Value Value::makeArray() {
    Value v;
    v.type_ = Type::Array;
    return v;
}
Value Value::makeObject() {
    Value v;
    v.type_ = Type::Object;
    return v;
}

long long Value::integer(long long def) const {
    if (type_ != Type::Number) return def;
    return static_cast<long long>(std::llround(num_));
}

bool Value::has(const std::string& key) const {
    if (type_ != Type::Object) return false;
    for (const auto& [k, v] : obj_)
        if (k == key) return true;
    return false;
}

const Value& Value::operator[](const std::string& key) const {
    if (type_ == Type::Object)
        for (const auto& [k, v] : obj_)
            if (k == key) return v;
    return kNull;
}

const Value& Value::operator[](size_t i) const {
    if (type_ == Type::Array && i < arr_.size()) return arr_[i];
    return kNull;
}

void Value::set(std::string key, Value v) {
    if (type_ != Type::Object) {
        type_ = Type::Object;
        arr_.clear();
    }
    for (auto& [k, existing] : obj_) {
        if (k == key) {
            existing = std::move(v);
            return;
        }
    }
    obj_.emplace_back(std::move(key), std::move(v));
}

// --------------------------------------------------------------------------------------------
// Recursive-descent parser
// --------------------------------------------------------------------------------------------
namespace {

class Parser {
public:
    Parser(const std::string& text) : s_(text) {}

    bool parse(Value& out, std::string& error) {
        skipWs();
        if (!parseValue(out)) {
            error = error_;
            return false;
        }
        skipWs();
        if (pos_ != s_.size()) {
            fail("trailing characters after JSON value");
            error = error_;
            return false;
        }
        return true;
    }

private:
    const std::string& s_;
    size_t pos_ = 0;
    std::string error_;
    bool failed_ = false;

    void fail(const std::string& msg) {
        if (failed_) return;
        failed_ = true;
        // Compute line/column from pos_.
        int line = 1, col = 1;
        for (size_t i = 0; i < pos_ && i < s_.size(); ++i) {
            if (s_[i] == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
        }
        error_ = "line " + std::to_string(line) + ", column " + std::to_string(col) + ": " + msg;
    }

    char peek() const { return pos_ < s_.size() ? s_[pos_] : '\0'; }

    void skipWs() {
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
                ++pos_;
            else
                break;
        }
    }

    bool parseValue(Value& out) {
        skipWs();
        if (pos_ >= s_.size()) {
            fail("unexpected end of input");
            return false;
        }
        char c = s_[pos_];
        switch (c) {
            case '{': return parseObject(out);
            case '[': return parseArray(out);
            case '"': {
                std::string str;
                if (!parseString(str)) return false;
                out = Value::makeString(std::move(str));
                return true;
            }
            case 't': case 'f': return parseBool(out);
            case 'n': return parseNull(out);
            default:
                if (c == '-' || (c >= '0' && c <= '9')) return parseNumber(out);
                fail("unexpected character");
                return false;
        }
    }

    bool parseObject(Value& out) {
        out = Value::makeObject();
        ++pos_;  // '{'
        skipWs();
        if (peek() == '}') {
            ++pos_;
            return true;
        }
        for (;;) {
            skipWs();
            if (peek() != '"') {
                fail("expected string key in object");
                return false;
            }
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (peek() != ':') {
                fail("expected ':' after object key");
                return false;
            }
            ++pos_;  // ':'
            Value val;
            if (!parseValue(val)) return false;
            out.set(std::move(key), std::move(val));
            skipWs();
            char c = peek();
            if (c == ',') {
                ++pos_;
                continue;
            }
            if (c == '}') {
                ++pos_;
                return true;
            }
            fail("expected ',' or '}' in object");
            return false;
        }
    }

    bool parseArray(Value& out) {
        out = Value::makeArray();
        ++pos_;  // '['
        skipWs();
        if (peek() == ']') {
            ++pos_;
            return true;
        }
        for (;;) {
            Value val;
            if (!parseValue(val)) return false;
            out.push(std::move(val));
            skipWs();
            char c = peek();
            if (c == ',') {
                ++pos_;
                continue;
            }
            if (c == ']') {
                ++pos_;
                return true;
            }
            fail("expected ',' or ']' in array");
            return false;
        }
    }

    bool parseString(std::string& out) {
        out.clear();
        ++pos_;  // opening '"'
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) break;
                char e = s_[pos_++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (!parseUnicodeEscape(out)) return false;
                        break;
                    }
                    default:
                        fail("invalid escape sequence");
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        fail("unterminated string");
        return false;
    }

    bool parseUnicodeEscape(std::string& out) {
        unsigned cp = 0;
        if (!readHex4(cp)) return false;
        // Surrogate pair.
        if (cp >= 0xD800 && cp <= 0xDBFF) {
            if (pos_ + 1 < s_.size() && s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
                pos_ += 2;
                unsigned low = 0;
                if (!readHex4(low)) return false;
                if (low >= 0xDC00 && low <= 0xDFFF)
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
            }
        }
        encodeUtf8(cp, out);
        return true;
    }

    bool readHex4(unsigned& out) {
        if (pos_ + 4 > s_.size()) {
            fail("truncated \\u escape");
            return false;
        }
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            v <<= 4;
            if (c >= '0' && c <= '9')
                v |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f')
                v |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                v |= unsigned(c - 'A' + 10);
            else {
                fail("invalid hex digit in \\u escape");
                return false;
            }
        }
        out = v;
        return true;
    }

    static void encodeUtf8(unsigned cp, std::string& out) {
        if (cp < 0x80) {
            out.push_back(char(cp));
        } else if (cp < 0x800) {
            out.push_back(char(0xC0 | (cp >> 6)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(char(0xE0 | (cp >> 12)));
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(char(0xF0 | (cp >> 18)));
            out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        }
    }

    bool parseBool(Value& out) {
        if (s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out = Value::makeBool(true);
            return true;
        }
        if (s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out = Value::makeBool(false);
            return true;
        }
        fail("invalid literal");
        return false;
    }

    bool parseNull(Value& out) {
        if (s_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out = Value();
            return true;
        }
        fail("invalid literal");
        return false;
    }

    bool parseNumber(Value& out) {
        size_t start = pos_;
        if (peek() == '-') ++pos_;
        while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        if (peek() == '.') {
            ++pos_;
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        if (peek() == 'e' || peek() == 'E') {
            ++pos_;
            if (peek() == '+' || peek() == '-') ++pos_;
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        if (pos_ == start) {
            fail("invalid number");
            return false;
        }
        try {
            out = Value::makeNumber(std::stod(s_.substr(start, pos_ - start)));
        } catch (...) {
            fail("number out of range");
            return false;
        }
        return true;
    }
};

}  // namespace

Value parse(const std::string& text, std::string& error) {
    error.clear();
    Parser p(text);
    Value root;
    if (!p.parse(root, error)) return Value();
    return root;
}

}  // namespace sim::json
