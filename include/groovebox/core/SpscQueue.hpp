#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace groovebox::core {

template <typename Item, std::size_t Capacity>
class SpscQueue final {
    static_assert(Capacity >= 2U, "SpscQueue necesita al menos dos posiciones");

public:
    bool push(const Item& item) noexcept
    {
        const auto write = writeIndex_.load(std::memory_order_relaxed);
        const auto next = increment(write);
        if (next == readIndex_.load(std::memory_order_acquire)) {
            return false;
        }

        items_[write] = item;
        writeIndex_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(Item& item) noexcept
    {
        const auto read = readIndex_.load(std::memory_order_relaxed);
        if (read == writeIndex_.load(std::memory_order_acquire)) {
            return false;
        }

        item = items_[read];
        readIndex_.store(increment(read), std::memory_order_release);
        return true;
    }

private:
    static constexpr std::size_t increment(const std::size_t index) noexcept
    {
        return (index + 1U) % Capacity;
    }

    std::array<Item, Capacity> items_{};
    alignas(64) std::atomic<std::size_t> writeIndex_{0};
    alignas(64) std::atomic<std::size_t> readIndex_{0};
};

} // namespace groovebox::core
