#include "engine/core/TurnScheduler.h"

#include <utility>

TurnScheduler::TurnScheduler(std::vector<int> order, std::function<bool(int)> alive)
    : order_(std::move(order)), alive_(std::move(alive))
{
}

bool TurnScheduler::begin()
{
    index_ = 0;
    done_ = false;
    return !order_.empty();
}

bool TurnScheduler::next(int& index)
{
    if (done_)
        return false;

    while (index_ < order_.size()) {
        const int candidate = order_[index_++];
        if (!alive_ || alive_(candidate)) {
            index = candidate;
            return true;
        }
    }

    done_ = true;
    return false;
}

bool TurnScheduler::done() const
{
    return done_ || index_ >= order_.size();
}