#include "luma/contracts/result.hpp"
#include <cstdio>
#include <initializer_list>
#include <type_traits>
#include <utility>

using namespace luma::contracts;
struct MoveOnly {
    int* count;
    explicit MoveOnly(int& c) noexcept : count(&c) { ++c; }
    MoveOnly(MoveOnly&& other) noexcept : count(std::exchange(other.count, nullptr)) {}
    MoveOnly(const MoveOnly&) = delete;
    ~MoveOnly() noexcept { if (count) --*count; }
};
struct AddressTrap {
    int value;
    AddressTrap* operator&() noexcept { return nullptr; }
};
static_assert(!std::is_copy_constructible_v<Result<int>>);
static_assert(std::is_nothrow_move_constructible_v<Result<MoveOnly>>);
static_assert([] { auto r = Result<int>::success(7); return r.ok() && *r.get() == 7; }());
int main() {
    auto good = Result<int>::success(42);
    if (!good.ok() || good.status() != Status::ok || !good.get() || *good.get() != 42) return 1;
    const auto& c = good;
    if (!c.get() || *c.get() != 42) return 2;
    for (Status status : {Status::invalid, Status::unauthorized, Status::conflict,
                          Status::busy, Status::resource_limit, Status::unsupported,
                          Status::timeout, Status::driver_fault}) {
        auto bad = Result<int>::failure(status);
        if (bad.ok() || bad.get() != nullptr || bad.status() != status) return 3;
    }
    for (Status status : {Status::ok, static_cast<Status>(255)}) {
        auto bad = Result<int>::failure(status);
        if (bad.ok() || bad.get() || bad.status() != Status::invalid) return 4;
    }
    auto statusValue = Result<Status>::success(Status::timeout);
    if (!statusValue.ok() || !statusValue.get() || *statusValue.get() != Status::timeout) return 8;
    auto trap = Result<AddressTrap>::success(AddressTrap{9});
    if (!trap.get() || trap.get()->value != 9) return 9;
    int count = 0;
    {
        auto first = Result<MoveOnly>::success(MoveOnly(count));
        if (count != 1 || !first.ok()) return 5;
        auto second = std::move(first);
        if (first.ok() || first.get() || first.status() != Status::invalid || !second.ok() || count != 1) return 6;
    }
    if (count != 0) return 7;
    std::puts("Result status, error, move and lifetime tests PASS");
    return 0;
}
