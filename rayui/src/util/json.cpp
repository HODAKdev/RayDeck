#include "util/json.h"

#include <stdlib.h>
#include <string.h>

const JsonValue* JsonValue::Get(const char* key) const
{
    if (type != Object) return NULL;
    for (size_t i = 0; i < keys.size(); i++)
        if (keys[i] == key) return &items[i];
    return NULL;
}

double JsonValue::Num(const char* key, double def) const
{
    const JsonValue* v = Get(key);
    if (!v) return def;
    if (v->type == Number) return v->number;
    if (v->type == String) return atof(v->text.c_str());
    return def;
}

std::string JsonValue::Str(const char* key, const char* def) const
{
    const JsonValue* v = Get(key);
    return (v && v->type == String) ? v->text : std::string(def);
}

namespace {

struct Parser
{
    const char* p;
    const char* end;
    int         depth = 0;

    void SkipWs() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }

    bool Literal(const char* word)
    {
        size_t n = strlen(word);
        if ((size_t)(end - p) < n || strncmp(p, word, n) != 0) return false;
        p += n;
        return true;
    }

    static void AppendUtf8(std::string& s, unsigned int cp)
    {
        if (cp < 0x80) s += (char)cp;
        else if (cp < 0x800) { s += (char)(0xC0 | (cp >> 6)); s += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { s += (char)(0xE0 | (cp >> 12)); s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F)); }
        else { s += (char)(0xF0 | (cp >> 18)); s += (char)(0x80 | ((cp >> 12) & 0x3F)); s += (char)(0x80 | ((cp >> 6) & 0x3F)); s += (char)(0x80 | (cp & 0x3F)); }
    }

    bool Hex4(unsigned int& out)
    {
        if (end - p < 4) return false;
        out = 0;
        for (int i = 0; i < 4; i++)
        {
            char c = *p++;
            out <<= 4;
            if (c >= '0' && c <= '9') out |= c - '0';
            else if (c >= 'a' && c <= 'f') out |= c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') out |= c - 'A' + 10;
            else return false;
        }
        return true;
    }

    bool ParseString(std::string& out)
    {
        if (p >= end || *p != '"') return false;
        p++;
        while (p < end && *p != '"')
        {
            char c = *p++;
            if (c != '\\') { out += c; continue; }
            if (p >= end) return false;
            char e = *p++;
            switch (e)
            {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u':
            {
                unsigned int cp;
                if (!Hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF && end - p >= 6 && p[0] == '\\' && p[1] == 'u')
                {
                    p += 2;
                    unsigned int lo;
                    if (!Hex4(lo)) return false;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                AppendUtf8(out, cp);
            } break;
            default: return false;
            }
        }
        if (p >= end) return false;
        p++;    // Closing quote
        return true;
    }

    bool ParseValue(JsonValue& v)
    {
        if (++depth > 64) return false;
        SkipWs();
        if (p >= end) return false;

        bool ok = true;
        char c = *p;
        if (c == '{')
        {
            v.type = JsonValue::Object;
            p++;
            SkipWs();
            if (p < end && *p == '}') p++;
            else for (;;)
            {
                SkipWs();
                std::string key;
                if (!ParseString(key)) { ok = false; break; }
                SkipWs();
                if (p >= end || *p != ':') { ok = false; break; }
                p++;
                v.keys.push_back(key);
                v.items.emplace_back();
                if (!ParseValue(v.items.back())) { ok = false; break; }
                SkipWs();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == '}') { p++; break; }
                ok = false;
                break;
            }
        }
        else if (c == '[')
        {
            v.type = JsonValue::Array;
            p++;
            SkipWs();
            if (p < end && *p == ']') p++;
            else for (;;)
            {
                v.items.emplace_back();
                if (!ParseValue(v.items.back())) { ok = false; break; }
                SkipWs();
                if (p < end && *p == ',') { p++; continue; }
                if (p < end && *p == ']') { p++; break; }
                ok = false;
                break;
            }
        }
        else if (c == '"') { v.type = JsonValue::String; ok = ParseString(v.text); }
        else if (Literal("true")) { v.type = JsonValue::Bool; v.boolean = true; }
        else if (Literal("false")) { v.type = JsonValue::Bool; v.boolean = false; }
        else if (Literal("null")) { v.type = JsonValue::Null; }
        else
        {
            char* stop = NULL;
            std::string num(p, (size_t)(end - p) < 64 ? (size_t)(end - p) : 64);
            v.number = strtod(num.c_str(), &stop);
            if (stop == num.c_str()) ok = false;
            else { v.type = JsonValue::Number; p += (stop - num.c_str()); }
        }

        depth--;
        return ok;
    }
};

} // namespace

bool JsonParse(const std::string& text, JsonValue& out)
{
    out = JsonValue();
    Parser parser;
    parser.p = text.data();
    parser.end = text.data() + text.size();
    if (!parser.ParseValue(out)) return false;
    parser.SkipWs();
    return parser.p == parser.end;
}
