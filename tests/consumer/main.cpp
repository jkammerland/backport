#include <backport/expected.hpp>
#include <backport/move_only_function.hpp>
#include <string>
#include <cassert>

int main() {
    backport::expected<int, std::string> e = 42;
    if (!e.has_value() || *e != 42) return 1;

    backport::move_only_function<int(int,int)> adder = [](int a, int b){ return a + b; };
    if (!adder || adder(2, 3) != 5) return 2;

    // null function pointer should make wrapper empty
    backport::move_only_function<void()> empty_fp{static_cast<void(*)()>(nullptr)};
    if (empty_fp) return 3;

    return 0;
}
