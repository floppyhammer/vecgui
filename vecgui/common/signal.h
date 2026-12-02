#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace vecgui {

using SignalConnectionId = uint64_t;

/**
 * @brief Modern, type-safe Signal/Slot implementation for VecGui.
 * Supports compile-time parameter checking, lambda slots, connection tracking, and disconnection.
 */
template <typename... Args>
class Signal {
public:
    using SlotType = std::function<void(Args...)>;

    Signal() = default;
    ~Signal() = default;

    // Non-copyable to prevent accidental copying of listeners, but movable.
    Signal(const Signal &) = delete;
    Signal &operator=(const Signal &) = delete;
    Signal(Signal &&) noexcept = default;
    Signal &operator=(Signal &&) noexcept = default;

    /**
     * @brief Connect a slot callback function to this signal.
     * @param slot Function or lambda with matching parameter types (void(Args...)).
     * @return Connection ID that can be used to disconnect later.
     */
    SignalConnectionId connect(SlotType slot) {
        if (!slot) {
            return 0;
        }
        SignalConnectionId id = next_id_++;
        slots_.push_back({id, std::move(slot)});
        return id;
    }

    /**
     * @brief Disconnect a slot by connection ID.
     */
    bool disconnect(SignalConnectionId id) {
        if (id == 0) {
            return false;
        }
        auto it = std::remove_if(slots_.begin(), slots_.end(), [id](const SlotEntry &entry) {
            return entry.id == id;
        });
        if (it != slots_.end()) {
            slots_.erase(it, slots_.end());
            return true;
        }
        return false;
    }

    /**
     * @brief Disconnect all connected slots.
     */
    void disconnect_all() {
        slots_.clear();
    }

    /**
     * @brief Emit the signal, calling all connected slots with the provided arguments.
     */
    void emit(Args... args) const {
        if (slots_.empty()) {
            return;
        }
        // Copy slots snapshot to safely handle slot disconnections/connections during emission
        auto current_slots = slots_;
        for (const auto &entry : current_slots) {
            if (entry.slot) {
                entry.slot(args...);
            }
        }
    }

    /**
     * @brief Function call operator overload for emitting the signal.
     */
    void operator()(Args... args) const {
        emit(std::forward<Args>(args)...);
    }

    /**
     * @brief Check if any slots are connected.
     */
    bool empty() const {
        return slots_.empty();
    }

    /**
     * @brief Get count of connected slots.
     */
    size_t slot_count() const {
        return slots_.size();
    }

private:
    struct SlotEntry {
        SignalConnectionId id;
        SlotType slot;
    };

    std::vector<SlotEntry> slots_;
    SignalConnectionId next_id_ = 1;
};

} // namespace vecgui
