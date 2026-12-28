#include "engine/core/Rng.h"

Rng::Rng(std::uint32_t seed) : engine_(seed) {}

std::uint32_t Rng::next()
{
    return static_cast<std::uint32_t>(engine_());
}

int Rng::range(int n)
{
    if (n <= 0)
        return 0;
    std::uniform_int_distribution<int> dist(0, n - 1);
    return dist(engine_);
}

bool Rng::chance(int percent)
{
    if (percent <= 0)
        return false;
    if (percent >= 100)
        return true;
    return range(100) < percent;
}