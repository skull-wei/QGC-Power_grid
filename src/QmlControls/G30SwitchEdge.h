#pragma once

#include <cmath>
#include <cstdint>

// Observe only fresh SDK samples, measured against a host monotonic clock.
class G30SwitchEdge
{
public:
    void reset()
    {
        _stable = _candidate = -1;
        _count = 0;
        _since = _last = -1;
    }

    static int position(int raw)
    {
        if (std::abs(raw - 1950) <= 80)
            return 0;
        if (std::abs(raw - 1500) <= 80)
            return 1;
        if (std::abs(raw - 1050) <= 80)
            return 2;
        return -1;
    }

    bool settled(int raw) const
    {
        return _stable >= 0 && _candidate == _stable && _count >= 3 && position(raw) == _stable;
    }

    int observe(int raw, std::int64_t now)
    {
        if (_last >= 0 && (now < _last || now - _last >= 500))
            reset();
        _last = now;
        const int value = position(raw);
        if (value < 0) {
            reset();
            return -1;
        }
        if (value != _candidate) {
            _candidate = value;
            _count = 1;
            _since = now;
            return -1;
        }
        if (_count < 3)
            ++_count;
        if (_count < 3 || now - _since < 200 || value == _stable)
            return -1;
        const bool baseline = _stable < 0;
        _stable = value;
        return baseline ? -1 : value;
    }

private:
    int _stable = -1;
    int _candidate = -1;
    int _count = 0;
    std::int64_t _since = -1;
    std::int64_t _last = -1;
};
