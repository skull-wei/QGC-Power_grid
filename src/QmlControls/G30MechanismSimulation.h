#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "G30FlightInput.h"

// Local simulation only. No transport or Vehicle dependency.
class G30MechanismSimulation
{
public:
    bool enabled = false;
    bool fault = false;
    bool bearing = false;
    bool liftOff = false;
    bool timeout = false;
    double front = 0;
    double rear = 0;
    double wheelTarget = 0;
    double wheelActual = 0;
    double clampInput = 0;
    std::array<int, 2> ratchet{{-1, -1}};
    std::array<int, 2> ratchetTarget{{-1, -1}};
    std::string status = "disabled";

    void stop(const std::string& reason)
    {
        enabled = false;
        wheelTarget = wheelActual = clampInput = 0;
        _wheelReady = false;
        _baseline = false;
        _motionAt = -1;
        _last = -1;
        _pending = {{false, false}};
        ratchetTarget = ratchet;
        status = reason;
    }

    bool enable(bool valid, int clamp, int wheel, int session)
    {
        if (fault) {
            status = "fault_reset_required";
            return false;
        }
        if (!valid) {
            status = "input_invalid";
            return false;
        }
        if (!G30FlightInput::centered(clamp) || !G30FlightInput::centered(wheel)) {
            status = "center_auxiliary_axes";
            return false;
        }
        stop("enabled");
        enabled = true;
        _session = session;
        return true;
    }

    void scenario(bool hasBearing, bool noLift)
    {
        bearing = hasBearing;
        liftOff = noLift;
        _wheelReady = false;
        wheelTarget = wheelActual = 0;
    }

    void injectFault()
    {
        fault = true;
        stop("simulated_fault");
    }

    void resetFault()
    {
        fault = false;
        stop("disabled");
    }

    void feed(bool valid, int session, int l1, int l2, int clamp, int wheel, std::int64_t now)
    {
        const double dt = _last < 0 ? 0 : std::clamp((now - _last) / 1000.0, 0.0, 0.2);
        _last = now;
        if (!enabled)
            return;
        if (!valid || session != _session || !G30FlightInput::validChannel(clamp) ||
            !G30FlightInput::validChannel(wheel) || button(l1) < 0 || button(l2) < 0) {
            stop("input_lost");
            return;
        }
        const std::array<int, 2> buttons{{button(l1), button(l2)}};
        if (!_baseline) {
            _buttons = buttons;
            _baseline = true;
        }
        for (int i = 0; i < 2; ++i) {
            if (buttons[i] != _buttons[i]) {
                _buttons[i] = buttons[i];
                ratchetTarget[i] = buttons[i];
                _pending[i] = true;
                _requested[i] = now;
            }
            if (_pending[i]) {
                if (timeout && now - _requested[i] >= 1200) {
                    injectFault();
                    status = "simulated_timeout";
                    return;
                }
                if (!timeout && now - _requested[i] >= 300) {
                    ratchet[i] = ratchetTarget[i];
                    _pending[i] = false;
                }
            }
        }
        clampInput = G30FlightInput::axis(clamp);
        const bool gate = bearing && liftOff && front >= 90 && rear >= 90;
        const double demand = G30FlightInput::axis(wheel);
        if (!gate)
            _wheelReady = false;
        else if (demand == 0)
            _wheelReady = true;
        wheelTarget = gate && _wheelReady ? demand : 0;
        if (timeout && (clampInput != 0 || wheelTarget != 0)) {
            if (_motionAt < 0)
                _motionAt = now;
            if (now - _motionAt >= 1200) {
                injectFault();
                status = "simulated_timeout";
                return;
            }
            wheelActual = 0;
            status = "waiting_simulated_feedback";
            return;
        }
        _motionAt = -1;
        front = std::clamp(front + clampInput * 30 * dt, 0.0, 100.0);
        rear = std::clamp(rear + clampInput * 30 * dt, 0.0, 100.0);
        // Re-evaluate after opening, so a clamp release cannot leave wheel demand active.
        if (front < 90 || rear < 90) {
            wheelTarget = 0;
            _wheelReady = false;
        }
        wheelActual = wheelTarget;
        if (clampInput != 0)
            status = clampInput > 0 ? "clamping" : "opening";
        else if (demand != 0 && wheelTarget == 0)
            status = gate ? "center_wheel_to_authorize" : "wheel_interlock";
        else if (wheelTarget != 0)
            status = "walking";
        else
            status = "ready";
    }

private:
    static int button(int raw) { return raw >= 1870 && raw <= 2000 ? 1 : raw >= 1000 && raw <= 1130 ? 0 : -1; }

    int _session = -1;
    bool _baseline = false;
    bool _wheelReady = false;
    std::int64_t _last = -1;
    std::int64_t _motionAt = -1;
    std::array<int, 2> _buttons{{0, 0}};
    std::array<bool, 2> _pending{{false, false}};
    std::array<std::int64_t, 2> _requested{{0, 0}};
};
