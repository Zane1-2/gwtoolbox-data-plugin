#include "JsonWriter.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

namespace {

int failures = 0;

void Expect(const std::string& name, const std::string& actual, const std::string& expected)
{
    if (actual == expected) {
        std::printf("ok   %s\n", name.c_str());
        return;
    }
    std::printf("FAIL %s\n  expected: %s\n  actual:   %s\n", name.c_str(), expected.c_str(), actual.c_str());
    failures++;
}

void ExpectTrue(const std::string& name, bool value)
{
    std::printf("%s %s\n", value ? "ok  " : "FAIL", name.c_str());
    if (!value) {
        failures++;
    }
}

enum class Color : uint32_t { Red = 2 };

} // namespace

int main()
{
    {
        gwdd::JsonWriter w(false);
        w.BeginObject().EndObject();
        Expect("empty object", w.str(), "{}");
        ExpectTrue("empty object complete", w.Complete());
    }
    {
        gwdd::JsonWriter w(false);
        w.BeginObject()
            .Field("name", "Tim")
            .Field("level", 20u)
            .Field("delta", -3)
            .Field("alive", true)
            .Field("hp", 0.5f)
            .Field("color", Color::Red)
            .EndObject();
        Expect("flat object", w.str(), R"({"name":"Tim","level":20,"delta":-3,"alive":true,"hp":0.5,"color":2})");
    }
    {
        gwdd::JsonWriter w(false);
        w.BeginObject().Key("skills").BeginArray().UInt(1).UInt(2).UInt(3).EndArray().Key("empty").BeginArray().EndArray().EndObject();
        Expect("arrays", w.str(), R"({"skills":[1,2,3],"empty":[]})");
    }
    {
        gwdd::JsonWriter w(false);
        w.BeginArray().BeginObject().Field("a", 1).EndObject().BeginObject().Field("b", 2).EndObject().EndArray();
        Expect("array of objects", w.str(), R"([{"a":1},{"b":2}])");
    }
    {
        gwdd::JsonWriter w(false);
        w.BeginObject().Field("s", "quote\" back\\ nl\n tab\t ctl\x01").EndObject();
        Expect("escaping", w.str(), R"({"s":"quote\" back\\ nl\n tab\t ctl\u0001"})");
    }
    {
        gwdd::JsonWriter w(false);
        w.BeginArray().Double(std::numeric_limits<double>::quiet_NaN()).Double(std::numeric_limits<double>::infinity()).Null().EndArray();
        Expect("non-finite numbers become null", w.str(), "[null,null,null]");
    }
    {
        gwdd::JsonWriter w(true);
        w.BeginObject().Field("a", 1).Key("b").BeginArray().UInt(2).EndArray().EndObject();
        Expect("pretty output", w.str(), "{\n  \"a\": 1,\n  \"b\": [\n    2\n  ]\n}");
    }
    {
        gwdd::JsonWriter w(false);
        w.BeginObject().Field("a", 1);
        ExpectTrue("unclosed object is not complete", !w.Complete());
        w.EndArray();
        ExpectTrue("mismatched close is ignored", !w.Complete());
        w.EndObject();
        ExpectTrue("closed object is complete", w.Complete());
    }

    if (failures) {
        std::printf("%d test(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("all tests passed\n");
    return EXIT_SUCCESS;
}
