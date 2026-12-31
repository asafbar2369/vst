#pragma once
// Tiny test registry: TEST(name) { CHECK(...); CHECK_EQ(a, b); }
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <map>
#include <string>
#include <vector>

namespace ens_test {

struct Case {
    const char* name;
    void (*fn)();
};

inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}

// Number of failed checks in the test currently running (reset by the runner).
inline int& failures() {
    static int n = 0;
    return n;
}

// Whether the test currently running left something out (reset by the runner). Skipped: it does not apply here. Blocked: it needs
// something that is not there, such as a ROM, and blockers() counts what.
inline bool& skipped() {
    static bool s = false;
    return s;
}
inline std::string& blocked() {
    static std::string s;
    return s;
}
inline std::map<std::string, int>& blockers() {
    static std::map<std::string, int> m;
    return m;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

// Sign-safe equality across integer types (no -Wsign-compare noise).
template <class A, class B>
bool equal(const A& a, const B& b) {
    if constexpr (std::is_integral_v<A> && std::is_integral_v<B>) {
        if constexpr (std::is_signed_v<A> == std::is_signed_v<B>) {
            return a == b;
        } else if constexpr (std::is_signed_v<A>) {
            return a >= 0 && static_cast<uint64_t>(a) == static_cast<uint64_t>(b);
        } else {
            return b >= 0 && static_cast<uint64_t>(a) == static_cast<uint64_t>(b);
        }
    } else {
        return a == b;
    }
}

template <class T>
void print_value(const T& v) {
    if constexpr (std::is_integral_v<T> && std::is_signed_v<T>) {
        const long long x = static_cast<long long>(v);
        if (x < 0) std::printf("-0x%llX", 0ULL - static_cast<unsigned long long>(x));
        else std::printf("0x%llX", static_cast<unsigned long long>(x));
    } else if constexpr (std::is_integral_v<T>) {
        std::printf("0x%llX", static_cast<unsigned long long>(v));
    } else {
        std::printf("<value>");
    }
}

template <class A, class B>
void check_eq(const A& a, const B& b, const char* sa, const char* sb, const char* file,
              int line) {
    if (equal(a, b)) return;
    ++failures();
    std::printf("  FAIL %s:%d: CHECK_EQ(%s, %s)\n    left  = ", file, line, sa, sb);
    print_value(a);
    std::printf("\n    right = ");
    print_value(b);
    std::printf("\n");
}

// Usage: [text | -text]...  runs the tests whose name contains one of the texts and none of the -texts.
inline bool wanted(const char* name, int argc, char** argv) {
    bool any = false, hit = false;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] == '-') {
            if (std::strstr(name, argv[i] + 1)) return false;
        } else {
            any = true;
            hit = hit || (argv[i][0] == '=' ? !std::strcmp(name, argv[i] + 1) : std::strstr(name, argv[i]) != nullptr);  // "=name": only that one
        }
    }
    return hit || !any;
}

inline int run(int argc, char** argv) {
    if (argc == 2 && !std::strcmp(argv[1], "--list")) {
        for (const auto& c : registry()) std::printf("%s\n", c.name);
        return 0;
    }
    int passed = 0, failed = 0, skips = 0, blocks = 0;
    for (const auto& c : registry()) {
        if (!wanted(c.name, argc, argv)) continue;
        failures() = 0;
        skipped() = false;
        blocked().clear();
        std::printf("[ RUN     ] %s\n", c.name);
        std::fflush(stdout);
        c.fn();
        // What a skipped or blocked test is for did not run, or not all of it: that is never a pass.
        const char* result = failures() ? "FAIL" : !blocked().empty() ? "BLOCKED" : skipped() ? "SKIPPED" : "PASS";
        ++(failures() ? failed : !blocked().empty() ? blocks : skipped() ? skips : passed);
        if (!failures() && !blocked().empty()) ++blockers()[blocked()];
        std::printf("[ %-7s ] %s\n", result, c.name);
        std::fflush(stdout);
    }
    for (const auto& [what, count] : blockers()) std::printf("blocked for want of %s: %d\n", what.c_str(), count);
    std::printf("%d PASS, %d FAIL, %d SKIPPED, %d BLOCKED\n", passed, failed, skips, blocks);
    return failed == 0 ? 0 : 1;
}

}  // namespace ens_test

#define ENS_CONCAT2(a, b) a##b
#define ENS_CONCAT(a, b) ENS_CONCAT2(a, b)

#define SKIP(...)                             \
    do {                                      \
        ::ens_test::skipped() = true;         \
        std::printf("  skip: " __VA_ARGS__);  \
        std::printf("\n");                    \
    } while (0)

#define BLOCKED(what)                             \
    do {                                          \
        ::ens_test::blocked() = (what);           \
        std::printf("  blocked: needs %s\n", ::ens_test::blocked().c_str()); \
    } while (0)

#define TEST(name)                                                              \
    static void name();                                                         \
    static ::ens_test::Registrar ENS_CONCAT(ens_reg_, name)(#name, &name);      \
    static void name()

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            ++::ens_test::failures();                                           \
            std::printf("  FAIL %s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
        }                                                                       \
    } while (0)

#define CHECK_EQ(a, b) ::ens_test::check_eq((a), (b), #a, #b, __FILE__, __LINE__)
