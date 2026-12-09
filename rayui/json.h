#pragma once

// Minimal JSON reader (enough for the store web APIs)

#include <string>
#include <vector>

struct JsonValue
{
    enum Type { Null, Bool, Number, String, Array, Object };

    Type                     type = Null;
    bool                     boolean = false;
    double                   number = 0.0;
    std::string              text;
    std::vector<JsonValue>   items;     // Array elements, or object values
    std::vector<std::string> keys;      // Object keys (same order as items)

    // Object member by key (NULL if missing or not an object)
    const JsonValue* Get(const char* key) const;

    // Helpers with defaults
    double      Num(const char* key, double def = 0.0) const;
    std::string Str(const char* key, const char* def = "") const;
};

// Parses a JSON document. Returns false if the text is not valid JSON.
bool JsonParse(const std::string& text, JsonValue& out);
