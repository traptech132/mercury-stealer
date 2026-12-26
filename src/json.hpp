#pragma once
// Minimal dependency-free JSON parser/serializer helpers (no exceptions).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

struct Json {
    enum Type { Null, Bool, Number, String, Array, Object };

    Type type = Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;      // decoded string value or raw number text
    std::string number_raw;
    std::vector<Json> items;
    std::map<std::string, Json> fields;
    bool valid = false;

    bool is_null() const { return type == Null; }
    bool is_object() const { return type == Object; }
    bool is_array() const { return type == Array; }
    bool is_string() const { return type == String; }
    bool is_number() const { return type == Number; }
    bool is_bool() const { return type == Bool; }

    const Json* find(const char* key) const {
        if (type != Object) return nullptr;
        auto it = fields.find(key);
        return it == fields.end() ? nullptr : &it->second;
    }

    const Json* at(size_t index) const {
        if (type != Array || index >= items.size()) return nullptr;
        return &items[index];
    }

    std::string as_string() const {
        if (type == String) return text;
        if (type == Number) return number_raw;
        if (type == Bool) return boolean ? "true" : "false";
        return "";
    }

    std::string get_string(const char* key, const std::string& fallback = "") const {
        const Json* v = find(key);
        if (!v) return fallback;
        std::string s = v->as_string();
        return s.empty() ? fallback : s;
    }

    std::string get_string_any(std::initializer_list<const char*> keys,
                               const std::string& fallback = "") const {
        for (const char* k : keys) {
            const Json* v = find(k);
            if (!v) continue;
            std::string s = v->as_string();
            if (!s.empty()) return s;
        }
        return fallback;
    }

    static Json parse(const std::string& input) {
        Json root;
        Parser p(input);
        if (!p.parse_value(root, 0)) return root;
        root.valid = true;
        return root;
    }

    static std::string escape(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 8);
        for (unsigned char c : s) {
            switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                default:
                    if (c < 0x20) {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
                        out += buf;
                    } else {
                        out += (char)c;
                    }
            }
        }
        return out;
    }

private:
    struct Parser {
        const std::string& s;
        size_t pos = 0;

        explicit Parser(const std::string& in) : s(in) {}

        void skip_ws() {
            while (pos < s.size()) {
                char c = s[pos];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') pos++;
                else break;
            }
        }

        bool parse_value(Json& out, int depth) {
            if (depth > 64) return false;
            skip_ws();
            if (pos >= s.size()) return false;
            char c = s[pos];
            if (c == '{') return parse_object(out, depth);
            if (c == '[') return parse_array(out, depth);
            if (c == '"') {
                std::string v;
                if (!parse_string(v)) return false;
                out.type = String;
                out.text = v;
                return true;
            }
            if (c == 't' && s.compare(pos, 4, "true") == 0) {
                out.type = Bool; out.boolean = true; pos += 4; return true;
            }
            if (c == 'f' && s.compare(pos, 5, "false") == 0) {
                out.type = Bool; out.boolean = false; pos += 5; return true;
            }
            if (c == 'n' && s.compare(pos, 4, "null") == 0) {
                out.type = Null; pos += 4; return true;
            }
            if (c == '-' || (c >= '0' && c <= '9')) return parse_number(out);
            return false;
        }

        bool parse_object(Json& out, int depth) {
            out.type = Object;
            pos++; // {
            skip_ws();
            if (pos < s.size() && s[pos] == '}') { pos++; return true; }
            while (pos < s.size()) {
                skip_ws();
                if (pos >= s.size() || s[pos] != '"') return false;
                std::string key;
                if (!parse_string(key)) return false;
                skip_ws();
                if (pos >= s.size() || s[pos] != ':') return false;
                pos++;
                Json value;
                if (!parse_value(value, depth + 1)) return false;
                out.fields[key] = std::move(value);
                skip_ws();
                if (pos >= s.size()) return false;
                if (s[pos] == ',') { pos++; continue; }
                if (s[pos] == '}') { pos++; return true; }
                return false;
            }
            return false;
        }

        bool parse_array(Json& out, int depth) {
            out.type = Array;
            pos++; // [
            skip_ws();
            if (pos < s.size() && s[pos] == ']') { pos++; return true; }
            while (pos < s.size()) {
                Json value;
                if (!parse_value(value, depth + 1)) return false;
                out.items.push_back(std::move(value));
                skip_ws();
                if (pos >= s.size()) return false;
                if (s[pos] == ',') { pos++; continue; }
                if (s[pos] == ']') { pos++; return true; }
                return false;
            }
            return false;
        }

        bool parse_string(std::string& out) {
            if (pos >= s.size() || s[pos] != '"') return false;
            pos++;
            while (pos < s.size()) {
                unsigned char c = (unsigned char)s[pos];
                if (c == '"') { pos++; return true; }
                if (c == '\\') {
                    pos++;
                    if (pos >= s.size()) return false;
                    char e = s[pos];
                    switch (e) {
                        case '"': out += '"'; break;
                        case '\\': out += '\\'; break;
                        case '/': out += '/'; break;
                        case 'b': out += '\b'; break;
                        case 'f': out += '\f'; break;
                        case 'n': out += '\n'; break;
                        case 'r': out += '\r'; break;
                        case 't': out += '\t'; break;
                        case 'u': {
                            uint32_t cp = 0;
                            pos++; // skip 'u'
                            if (!read_hex4(cp)) return false;
                            if (cp >= 0xD800 && cp <= 0xDBFF) {
                                if (pos + 2 <= s.size() && s[pos] == '\\' && s[pos + 1] == 'u') {
                                    pos += 2;
                                    uint32_t low = 0;
                                    if (!read_hex4(low)) return false;
                                    if (low >= 0xDC00 && low <= 0xDFFF) {
                                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                                    } else {
                                        append_utf8(out, 0xFFFD);
                                        cp = low;
                                    }
                                } else {
                                    cp = 0xFFFD;
                                }
                            } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                                cp = 0xFFFD;
                            }
                            append_utf8(out, cp);
                            // pos already advanced past the four hex digits.
                            continue;
                        }
                        default: out += e; break;
                    }
                    pos++;
                    continue;
                }
                if (c < 0x20) return false;
                out += (char)c;
                pos++;
            }
            return false;
        }

        bool read_hex4(uint32_t& out) {
            if (pos + 4 > s.size()) return false;
            uint32_t v = 0;
            for (int i = 0; i < 4; i++) {
                char h = s[pos + i];
                v <<= 4;
                if (h >= '0' && h <= '9') v |= (uint32_t)(h - '0');
                else if (h >= 'a' && h <= 'f') v |= (uint32_t)(h - 'a' + 10);
                else if (h >= 'A' && h <= 'F') v |= (uint32_t)(h - 'A' + 10);
                else return false;
            }
            pos += 4;
            out = v;
            return true;
        }

        static void append_utf8(std::string& out, uint32_t cp) {
            if (cp <= 0x7F) {
                out += (char)cp;
            } else if (cp <= 0x7FF) {
                out += (char)(0xC0 | (cp >> 6));
                out += (char)(0x80 | (cp & 0x3F));
            } else if (cp <= 0xFFFF) {
                out += (char)(0xE0 | (cp >> 12));
                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                out += (char)(0x80 | (cp & 0x3F));
            } else {
                out += (char)(0xF0 | (cp >> 18));
                out += (char)(0x80 | ((cp >> 12) & 0x3F));
                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                out += (char)(0x80 | (cp & 0x3F));
            }
        }

        bool parse_number(Json& out) {
            const char* start = s.c_str() + pos;
            char* end = nullptr;
            double value = std::strtod(start, &end);
            if (end == start) return false;
            size_t consumed = (size_t)(end - start);
            out.type = Number;
            out.number = value;
            out.number_raw = s.substr(pos, consumed);
            pos += consumed;
            return true;
        }
    };
};

// Depth-first search for the first scalar value under any of the given keys.
inline const Json* json_deep_find(const Json& node, const std::vector<std::string>& keys) {
    if (node.type == Json::Object) {
        for (const auto& k : keys) {
            auto it = node.fields.find(k);
            if (it == node.fields.end()) continue;
            if (it->second.type != Json::Object && it->second.type != Json::Array)
                return &it->second;
        }
        for (const auto& kv : node.fields) {
            const Json* r = json_deep_find(kv.second, keys);
            if (r) return r;
        }
    } else if (node.type == Json::Array) {
        for (const auto& v : node.items) {
            const Json* r = json_deep_find(v, keys);
            if (r) return r;
        }
    }
    return nullptr;
}

inline std::string json_deep_string(const Json& node, const std::vector<std::string>& keys,
                                    const std::string& fallback = "") {
    const Json* v = json_deep_find(node, keys);
    if (!v) return fallback;
    std::string s = v->as_string();
    return s.empty() ? fallback : s;
}

// Collect object records for a Chromelevator dump: finds every object that carries
// at least one candidate field, recursing through arrays/objects and JSON-lines input.
inline void json_collect_records(const Json& node, const std::vector<std::string>& candidate_keys,
                                 std::vector<const Json*>& out) {
    if (node.type == Json::Array) {
        for (const auto& item : node.items) json_collect_records(item, candidate_keys, out);
        return;
    }
    if (node.type != Json::Object) return;
    for (const auto& k : candidate_keys) {
        if (node.fields.find(k) != node.fields.end()) {
            out.push_back(&node);
            return;
        }
    }
    for (const auto& kv : node.fields) json_collect_records(kv.second, candidate_keys, out);
}

inline std::vector<Json> json_parse_documents(const std::string& content) {
    std::vector<Json> docs;
    Json root = Json::parse(content);
    if (root.valid) {
        docs.push_back(std::move(root));
        return docs;
    }
    size_t start = 0;
    while (start < content.size()) {
        size_t end = content.find('\n', start);
        if (end == std::string::npos) end = content.size();
        std::string line = content.substr(start, end - start);
        // Trim whitespace.
        size_t a = 0, b = line.size();
        while (a < b && (unsigned char)line[a] <= ' ') a++;
        while (b > a && (unsigned char)line[b - 1] <= ' ') b--;
        if (b > a) {
            line = line.substr(a, b - a);
            if (line.size() >= 2) {
                Json obj = Json::parse(line);
                if (obj.valid) docs.push_back(std::move(obj));
            }
        }
        start = end + 1;
    }
    return docs;
}
