#pragma once

#include <cstdint>

// A command is confirmed only by a matching heartbeat newer than its dispatch.
class G30CommandState
{
public:
    enum class Kind
    {
        None,
        Mode,
        Arm,
        Disarm
    };
    enum class Result
    {
        Idle,
        Waiting,
        Confirmed,
        Rejected,
        TimedOut,
        Cancelled
    };

    bool begin(Kind kind, std::int64_t now)
    {
        if (pending() || kind == Kind::None)
            return false;
        _kind = kind;
        _result = Result::Waiting;
        _started = now;
        _dispatchHeartbeat = _heartbeat;
        return true;
    }

    void heartbeat(bool matches)
    {
        ++_heartbeat;
        if (pending() && matches && _heartbeat > _dispatchHeartbeat)
            _result = Result::Confirmed;
    }

    void tick(std::int64_t now)
    {
        if (pending() && now - _started >= 5000)
            _result = Result::TimedOut;
    }

    void reject()
    {
        if (pending())
            _result = Result::Rejected;
    }

    static bool modeAllowed(int position) { return position == 0 || position == 2; }

    void cancel()
    {
        if (pending())
            _result = Result::Cancelled;
    }

    bool pending() const { return _result == Result::Waiting; }

    Kind kind() const { return _kind; }

    Result result() const { return _result; }

private:
    Kind _kind = Kind::None;
    Result _result = Result::Idle;
    std::int64_t _started = 0;
    std::uint64_t _heartbeat = 0;
    std::uint64_t _dispatchHeartbeat = 0;
};

class G30ModeIntent
{
public:
    void clear()
    {
        _position = -1;
        _at = -1;
    }

    void replace(int position, std::int64_t now)
    {
        clear();
        if (G30CommandState::modeAllowed(position)) {
            _position = position;
            _at = now;
        }
    }

    bool exists() const { return _position >= 0; }

    int position() const { return _position; }

    bool valid(int physicalPosition, std::int64_t now) const
    {
        return exists() && _position == physicalPosition && now >= _at && now - _at <= 6000;
    }

private:
    int _position = -1;
    std::int64_t _at = -1;
};

// Explicit ground enable may apply its first stable mode once. Armed recovery stays passive.
class G30EnableModeSync
{
public:
    void begin(bool armed, std::int64_t now)
    {
        _pending = !armed;
        _started = now;
    }

    void cancel() { _pending = false; }

    bool pending() const { return _pending; }

    int take(bool armed, bool settled, int position, std::int64_t now)
    {
        if (!_pending)
            return -1;
        if (armed || now < _started || now - _started >= 3000) {
            cancel();
            return -1;
        }
        if (!settled || position < 0 || position > 2)
            return -1;
        cancel();
        return position;  // Offboard still goes through the session readiness gate.
    }

private:
    bool _pending = false;
    std::int64_t _started = 0;
};
