// Grundklasse aller Pruefungen, gleichbedeutend mit `McpTestSuite` im Godot-Projekt.
#pragma once

#include "engine/engine.h"

namespace ddd {

class McpTestSuite : public RefCounted {
    DDD_CLASS(McpTestSuite, RefCounted)
public:
    virtual String suite_name() {
        return "unnamed"_s;
    }
    virtual void suite_setup(Dictionary) {}
    virtual void setup() {}
    virtual void teardown() {}
    virtual void suite_teardown() {}

    void assert_true(bool condition, String message = String());
    void assert_false(bool condition, String message = String());
    void assert_eq(Variant actual, Variant expected, String message = String());
    void assert_ne(Variant actual, Variant not_expected, String message = String());
    void assert_gt(Variant actual, Variant threshold, String message = String());
    void assert_has_key(Variant dictionary, String key, String message = String());
    void assert_contains(Variant haystack, Variant needle, String message = String());
    void skip(String reason = String());
    void skip_suite(String reason);
    void fail_setup(String reason);
    void expect_script_error_containing(String text);
    Ref<Object> track(Ref<Object> object);

    void reset();
    void free_tracked();

    bool _failed = false, _skipped = false, _suite_skipped = false, _suite_failed = false;
    String _message, _skip_reason;
    Int _assertion_count = 0;
private:
    void fail(const String& message, const String& otherwise);
    std::vector<Ref<Object>> tracked_;
};

}  // namespace ddd
