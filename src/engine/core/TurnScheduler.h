#ifndef ENGINE_CORE_TURN_SCHEDULER_H
#define ENGINE_CORE_TURN_SCHEDULER_H

#include <cstddef>
#include <functional>
#include <vector>

// Iterates one round in a fixed initiative order, skipping dead/non-alive
// participants. std-only; the combat facade supplies the order/alive predicate.
class TurnScheduler
{
public:
    TurnScheduler(std::vector<int> order, std::function<bool(int)> alive);

    bool begin();
    bool next(int& index);
    bool done() const;

private:
    std::vector<int> order_;
    std::function<bool(int)> alive_;
    std::size_t index_ = 0;
    bool done_ = false;
};

#endif // ENGINE_CORE_TURN_SCHEDULER_H