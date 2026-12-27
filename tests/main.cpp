// Testlauf: `ddd_tests [Teil des Dateinamens] [--part=i/n]`
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "engine/files.h"
#include "game/autoloads.h"
#include "tests/suite.h"

using namespace ddd;

namespace ddd {

void McpTestSuite::fail(const String& message, const String& otherwise) {
    if (_failed)
        return;
    _failed = true;
    _message = message.is_empty() ? otherwise : message;
}
void McpTestSuite::assert_true(bool condition, String message) {
    ++_assertion_count;
    if (!condition)
        fail(message, "Expected true"_s);
}
void McpTestSuite::assert_false(bool condition, String message) {
    ++_assertion_count;
    if (condition)
        fail(message, "Expected false"_s);
}
void McpTestSuite::assert_eq(Variant actual, Variant expected, String message) {
    ++_assertion_count;
    if (!_failed && !(actual == expected))
        fail(message, str("Expected "_s, expected, ", got "_s, actual));
}
void McpTestSuite::assert_ne(Variant actual, Variant not_expected, String message) {
    ++_assertion_count;
    if (!_failed && actual == not_expected)
        fail(message, str("Expected value != "_s, not_expected));
}
void McpTestSuite::assert_gt(Variant actual, Variant threshold, String message) {
    ++_assertion_count;
    if (!_failed && !(actual > threshold))
        fail(message, str("Expected "_s, actual, " > "_s, threshold));
}
void McpTestSuite::assert_has_key(Variant dictionary, String key, String message) {
    ++_assertion_count;
    const Dictionary* values = dictionary.peek<Dictionary>();
    if (!values || !values->has(key))
        fail(message, "Missing key: "_s + key);
}
void McpTestSuite::assert_contains(Variant haystack, Variant needle, String message) {
    ++_assertion_count;
    const String* text = haystack.peek<String>();
    const bool found = text ? text->contains(needle.stringify()) : haystack.type() == TYPE_ARRAY && contains(haystack, needle);
    if (!found)
        fail(message, str("'"_s, needle, "' not found in '"_s, haystack, "'"_s));
}
void McpTestSuite::skip(String reason) {
    _skipped = true;
    _skip_reason = reason;
}
void McpTestSuite::skip_suite(String reason) {
    _suite_skipped = true;
    _skip_reason = reason;
}
void McpTestSuite::fail_setup(String reason) {
    _suite_failed = true;
    _message = reason;
}
void McpTestSuite::expect_script_error_containing(String) {}
Ref<Object> McpTestSuite::track(Ref<Object> object) {
    tracked_.push_back(object);
    return object;
}
void McpTestSuite::reset() {
    _failed = _skipped = false;
    _message = _skip_reason = String();
    _assertion_count = 0;
}
void McpTestSuite::free_tracked() {
    for (const Ref<Object>& object : tracked_)
        if (object && !is<RefCounted>(object) && !object->is_queued_for_deletion())
            object->free();
    tracked_.clear();
}

}  // namespace ddd

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
//
#include <dbghelp.h>
#endif

namespace {

// Schreibt die Zeilen, die zu einem Skriptfehler fuehrten.
void print_trace(const std::string& text) {
#ifdef _WIN32
    static const bool ready = SymSetOptions(SYMOPT_LOAD_LINES) && SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    std::string out = "Spur: " + text;
    void* frames[40];
    const int count = ready ? CaptureStackBackTrace(2, 40, frames, nullptr) : 0;
    for (int i = 0, shown = 0; i < count && shown < 9; ++i) {
        IMAGEHLP_LINE64 line{sizeof(line)};
        DWORD offset = 0;
        if (!SymGetLineFromAddr64(GetCurrentProcess(), DWORD64(frames[i]) - 1, &offset, &line))
            continue;
        const std::string file = line.FileName;
        const std::size_t at = file.rfind("die-dunkle-dimension-sdl");
        if (at == std::string::npos || file.find("main.cpp") != std::string::npos)
            continue;
        out += " < " + file.substr(at + 25) + ":" + std::to_string(line.LineNumber);
        ++shown;
    }
    std::fprintf(stderr, "%s\n", out.c_str());
#endif
}

// Fuehrt einen Schritt aus und meldet, ob er ohne Skriptfehler durchlief.
template <class F>
void step(F&& work) {
    try {
        work();
    } catch (const ScriptError& error) {
        report_script_error(error.what());
    }
}

}  // namespace

// Manche Pruefungen lesen Quelltext oder Berichte des Godot-Projekts. Ohne dieses (Umgebungsvariable DDD_GODOT) sagen sie nichts aus.
bool needs_godot_project(const std::string& test) {
    if (!OS::get_environment("DDD_GODOT"_s).is_empty())
        return false;
    // Zaehlen die Berichte im Ordner docs, von dem hier nur ein Teil liegt
    if (test == "test_the_implementation_document_genre_is_large_enough_to_matter" || test == "test_every_audit_document_carries_the_snapshot_notice")
        return true;
    // Den Ordner gibt es auch hier (Effektdateien), aber ohne Quelltext: wer ihn durchsucht, meint das GDScript
    if (std::ranges::any_of(files::listed(), [](const std::string& path) { return path.starts_with("res://scripts"); }))
        return true;
    return std::ranges::any_of(files::missing(), [](const std::string& path) {
        return path.starts_with("res://scripts") || path.starts_with("res://docs") || path.starts_with("res://tools") || path.starts_with("res://tests/test_") ||
               path.starts_with("res://tests/greeting_");
    });
}

// Stichproben des Hauptfadens: welche Funktionen kosten Zeit? (`DDD_PROFILE=1`)
void profile_main_thread() {
#ifdef _WIN32
    HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, GetCurrentThreadId());
    std::thread([thread] {
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
        SymInitialize(GetCurrentProcess(), nullptr, TRUE);
        std::map<DWORD64, int> self, total;
        const auto start_of = [](DWORD64 address) {
            DWORD64 base = 0;
            const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(address, &base, nullptr);
            return f ? base + f->BeginAddress : address;
        };
        for (int sample = 1;; ++sample) {
            Sleep(2);
            if (SuspendThread(thread) == DWORD(-1))
                return;
            CONTEXT context{};
            context.ContextFlags = CONTEXT_FULL;
            GetThreadContext(thread, &context);
            DWORD64 found[80];
            int count = 0;
            while (count < 80 && context.Rip) {
                found[count++] = context.Rip;
                DWORD64 base = 0, frame = 0;
                void* data = nullptr;
                const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(context.Rip, &base, nullptr);
                if (f) {
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, f, &context, &data, &frame, nullptr);
                } else {
                    context.Rip = *reinterpret_cast<DWORD64*>(context.Rsp);
                    context.Rsp += 8;
                }
            }
            ResumeThread(thread);
            std::set<DWORD64> seen;
            for (int i = 0; i < count; ++i) {
                const DWORD64 f = start_of(found[i]);
                self[f] += i == 0;
                total[f] += seen.insert(f).second;
            }
            if (sample % 250)
                continue;
            for (const auto* table : {&self, &total}) {
                std::vector<std::pair<int, DWORD64>> order;
                for (const auto& [address, hits] : *table)
                    order.push_back({hits, address});
                std::sort(order.rbegin(), order.rend());
                std::fprintf(stderr, table == &self ? "== eigen\n" : "== gesamt\n");
                for (std::size_t i = 0; i < 45 && i < order.size(); ++i) {
                    char buffer[sizeof(SYMBOL_INFO) + 400] = {};
                    auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
                    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
                    symbol->MaxNameLen = 400;
                    SymFromAddr(GetCurrentProcess(), order[i].second, nullptr, symbol);
                    std::fprintf(stderr, "%5.1f%% %.150s\n", 100.0 * order[i].first / sample, symbol->Name);
                }
            }
        }
    }).detach();
#endif
}

int main(int argc, char** argv) {
    std::string only;
    std::size_t part = 0, parts = 1;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument.starts_with("--part=")) {
            part = std::size_t(std::atoi(argument.c_str() + 7));
            parts = std::size_t(std::atoi(argument.c_str() + argument.find('/') + 1));
        } else {
            only = argument;
        }
    }
    if (std::getenv("DDD_PROFILE"))
        profile_main_thread();
    if (std::getenv("DDD_TRACE"))
        on_script_error = print_trace;
    // Zahl der ausgefuehrten Pruefschritte je Test, fuer den Abgleich mit der Godot-Fassung
    const bool count = std::getenv("DDD_COUNT") != nullptr;
    files::add_root(DDD_SOURCE_DIR "/tests/res"_s);
    if (const String godot = OS::get_environment("DDD_GODOT"_s); !godot.is_empty())
        files::add_root(godot);
    install_autoloads();
    main_tree()->advance(0.0);

    int suites = 0, total = 0, failed = 0, skipped = 0, without_source = 0;
    std::vector<std::string> failures;
    std::size_t number = 0;
    for (ClassInfo* info : classes_below("res://tests/")) {
        if (info->path.find(only) == std::string::npos || number++ % parts != part)
            continue;
        ++suites;
        const auto started = std::chrono::steady_clock::now();
        std::printf("[suite] %s\n", info->path.c_str());
        std::fflush(stdout);
        const Ref<McpTestSuite> suite = cast<McpTestSuite>(info->create());
        step([&] { suite->suite_setup(Dictionary()); });
        for (const auto& [name, test] : info->tests) {
            ++total;
            suite->reset();
            const Int errors = script_error_count();
            files::missing().clear();
            files::listed().clear();
            step([&] { suite->setup(); });
            step([&] { test(&*suite); });
            step([&] { suite->teardown(); });
            if (count)
                std::printf("PRUEFSCHRITTE %s %s %lld\n", info->path.substr(12, info->path.size() - 15).c_str(), name.c_str(), static_cast<long long>(suite->_assertion_count));
            const std::string title = suite->suite_name().utf8() + " :: " + name + " -- ";
            const bool wrong = script_error_count() != errors || suite->_failed;
            if (wrong && needs_godot_project(name)) {
                ++skipped;
                ++without_source;
                std::printf("[ohne Godot-Projekt] %s :: %s\n", suite->suite_name().utf8().c_str(), name.c_str());
            } else if (script_error_count() != errors) {
                ++failed;
                failures.push_back(title + "SKRIPTFEHLER " + last_script_error());
            } else if (suite->_skipped) {
                std::printf("  UEBERSPRUNGEN %s: %s\n", name.c_str(), suite->_skip_reason.utf8().c_str());
                ++skipped;
            } else if (suite->_failed) {
                ++failed;
                failures.push_back(title + suite->_message.utf8());
            }
            step([&] { suite->free_tracked(); });
        }
        step([&] { suite->suite_teardown(); });
        const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started);
        if (spent.count() > 1500)
            std::printf("[langsam] %lld ms %s\n", static_cast<long long>(spent.count()), info->path.c_str());
    }
    std::printf("SUITEN=%d TESTS=%d FEHLER=%d UEBERSPRUNGEN=%d\n", suites, total, failed, skipped);
    if (without_source > 0)
        std::printf("Davon %d uebersprungen, weil sie Quelltext oder Berichte des Godot-Projekts lesen (Ordner in DDD_GODOT angeben).\n", without_source);
    for (const std::string& line : failures)
        std::printf("  FEHLER %s\n", line.c_str());
    std::fflush(stdout);
    // Ohne Abbau des Szenenbaums enden: das Betriebssystem raeumt auf.
    std::_Exit(failed > 0 ? 1 : 0);
}
