// SPDX-License-Identifier: MIT
#include "co/json.h"
#include "co/string.h"
#include <cerrno>
#include <cstdio>
#include <cstring>

#define VERIFY(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main() {
    const char input[] = "AB\0C";
    co::string bytes, text;
    bytes.append(input, sizeof(input) - 1);
    text.append(input);
    VERIFY(bytes.size() == 4 && text.size() == 2);
    VERIFY(bytes.compare(input, 4) == 0 && std::strlen(bytes.c_str()) == 2);
    VERIFY(bytes.find('\0', 1, 1) == co::string::npos);
    VERIFY(bytes.find('\0', 1, 2) == 2);
    VERIFY(bytes.find("\0C", 1, 2) == 2 && bytes.find("\0C", 1) == 1);
    VERIFY(bytes.find("", bytes.size()) == co::string::npos);
    bytes.append(bytes.data() + 1, bytes.size() - 1);
    VERIFY(bytes.compare("AB\0CB\0C", 7) == 0 && bytes.c_str()[7] == '\0');
    co::string fields;
    fields << -7 << '/' << co::decimal(1.239, 2);
    VERIFY(fields == "-7/1.23");
    int error = -1;
    VERIFY(co::stou32("0", &error) == 0 && error == 0);
    VERIFY(co::stou32("4294967296", &error) == 0 && error == ERANGE);
    VERIFY(co::stou64("4294967296", &error) == 4294967296ULL && error == 0);

    const char wire[] = R"({"zero":0,"text":"0","nil":null}!)";
    json::any doc, rejected;
    VERIFY(!rejected.parse_from(wire));
    VERIFY(doc.parse_from(wire, sizeof(wire) - 2));
    VERIFY(doc.get("zero").is_int() && doc.get("zero").as_int() == 0);
    VERIFY(!doc.get("text").is_int() && doc.get("text").as_int() == 0);
    VERIFY(doc.has_member("nil") && doc.get("nil").is_null());
    VERIFY(!doc.has_member("missing") && doc.get("missing").is_null());
    VERIFY(doc.object_size() == 3);
    doc.set("row", "ids", 2, 7);
    VERIFY(doc.get("row", "ids", 1).is_null());
    json::any copy;
    VERIFY(copy.parse_from(doc.str()) && copy.get("row", "ids", 2) == 7);
    unsigned count = 0;
    for (auto it = copy.begin(); it != copy.end(); ++it) {
        VERIFY(it.key() && &it.value() == &copy.get(it.key()));
        ++count;
    }
    VERIFY(count == 4);
    auto values = json::array({1, 2, 3});
    json::any item(4);
    values.push_back(item);
    VERIFY(item.is_null());
    auto stable = values.dup();
    values.remove(uint32(0));
    stable.erase(uint32(0));
    VERIFY(values.str() == "[4,2,3]" && stable.str() == "[2,3,4]");
    return 0;
}
