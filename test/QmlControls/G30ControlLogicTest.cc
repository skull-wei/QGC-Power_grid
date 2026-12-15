#include <iostream>
#include <stdexcept>
#include <string>

#include "G30CommandState.h"
#include "G30FlightInput.h"
#include "G30MechanismSimulation.h"
#include "G30SwitchEdge.h"

#ifndef G30_CONTROL_STANDALONE
#include "G30ControlLogicTest.h"
#endif

static bool runControlLogic(std::string& error, int& checks)
{
    auto check = [&](bool condition, const char* name) {
        ++checks;
        if (!condition)
            throw std::runtime_error(name);
    };
    try {
        G30CommandState command;
        command.heartbeat(true);
        check(command.begin(G30CommandState::Kind::Mode, 100), "begin mode");
        check(command.pending(), "cached heartbeat cannot confirm a new request");
        check(!command.begin(G30CommandState::Kind::Arm, 101), "busy transaction rejects arm");
        command.heartbeat(false);
        check(command.pending(), "wrong mode heartbeat cannot confirm");
        command.heartbeat(true);
        check(command.result() == G30CommandState::Result::Confirmed, "fresh matching heartbeat confirms");
        check(command.begin(G30CommandState::Kind::Arm, 200), "arm starts after mode confirmation");
        command.tick(5199);
        check(command.pending(), "before timeout");
        command.tick(5200);
        check(command.result() == G30CommandState::Result::TimedOut, "timeout independent of SDK sample progress");
        command.heartbeat(true);
        check(command.result() == G30CommandState::Result::TimedOut, "late heartbeat does not revive timeout");
        command.begin(G30CommandState::Kind::Disarm, 5300);
        command.reject();
        check(command.result() == G30CommandState::Result::Rejected, "rejection ends transaction");
        command.heartbeat(true);
        check(command.result() == G30CommandState::Result::Rejected, "late feedback does not revive rejected command");
        command.begin(G30CommandState::Kind::Mode, 5400);
        command.cancel();
        check(command.result() == G30CommandState::Result::Cancelled, "session invalidation cancels");
        command.heartbeat(true);
        check(!command.pending(), "cancelled request not replayed");
        check(!command.begin(G30CommandState::Kind::None, 5500), "invalid command rejected");
        check(G30CommandState::modeAllowed(0) && G30CommandState::modeAllowed(2), "manual modes enabled");
        check(!G30CommandState::modeAllowed(1), "Offboard gate closed without readiness provider");
        check(!G30CommandState::modeAllowed(-1) && !G30CommandState::modeAllowed(3), "unknown modes rejected");

        G30ModeIntent intent;
        intent.replace(0, 100);
        check(intent.valid(0, 6100), "bounded waiting mode intent");
        check(!intent.valid(0, 6101), "intent expires at six seconds");
        check(!intent.valid(2, 101), "leaving physical destination invalidates old intent");
        intent.replace(2, 200);
        check(intent.position() == 2 && intent.valid(2, 201), "latest mode supersedes old mode");
        intent.replace(1, 300);
        check(!intent.exists(), "Offboard rejection removes old unsent mode");
        intent.replace(0, 400);
        intent.clear();
        check(!intent.exists(), "stop and rebind clear mode intent");

        G30EnableModeSync sync;
        for (int position : {0, 1, 2}) {
            sync.begin(false, 100);
            check(sync.take(false, false, position, 200) == -1, "enable sync waits for stable switch");
            check(sync.take(false, true, position, 300) == position, "ground enable applies first stable destination");
            check(sync.take(false, true, position, 400) == -1, "ground enable does not repeat held mode");
            sync.begin(true, 500);
            check(sync.take(true, true, position, 700) == -1, "armed enable never auto switches mode");
        }
        sync.begin(false, 1000);
        check(sync.take(true, true, 0, 1200) == -1, "arming during enable cancels automatic sync");
        check(sync.take(false, true, 0, 1300) == -1, "disarming later does not revive cancelled sync");
        sync.begin(false, 2000);
        check(sync.take(false, false, -1, 2200) == -1, "unknown switch cannot sync mode");
        check(sync.take(false, true, 2, 5000) == -1, "initial sync expires without stable data");
        check(sync.take(false, true, 2, 5100) == -1, "expired sync cannot replay");
        sync.begin(false, 6000);
        sync.cancel();
        check(sync.take(false, true, 0, 6200) == -1, "stop cancels initial sync");
        sync.begin(true, 7000);
        check(sync.take(false, true, 0, 7200) == -1, "armed recovery stays passive even after disarm");
        check(!G30CommandState::modeAllowed(1), "initial Offboard destination remains gated");

        G30SwitchEdge edge;
        std::int64_t now = 0;
        for (int raw : {1950, 1500, 1050}) {
            edge.reset();
            check(edge.observe(raw, now) == -1, "first sample passive");
            check(edge.observe(raw, now + 100) == -1, "second sample passive");
            check(edge.observe(raw, now + 200) == -1, "first stable position is baseline");
            check(edge.settled(raw), "stable baseline observed");
            for (int i = 3; i < 8; ++i)
                check(edge.observe(raw, now + i * 100) == -1, "held switch never repeats");
            now += 1000;
        }
        edge.reset();
        for (int i = 0; i < 3; ++i)
            edge.observe(1950, now + i * 100);
        now += 300;
        edge.observe(1500, now);
        check(edge.observe(1500, now + 100) == -1, "brief middle passage does not dispatch");
        check(!edge.settled(1500), "intermediate candidate not dispatchable");
        edge.observe(1050, now + 200);
        edge.observe(1050, now + 300);
        check(edge.observe(1050, now + 400) == 2, "final physical destination dispatches once");
        check(edge.observe(1050, now + 500) == -1, "destination not repeated");
        edge.observe(1950, now + 600);
        edge.observe(1950, now + 601);
        check(edge.observe(1950, now + 602) == -1, "three samples alone cannot bypass elapsed stability time");
        check(edge.observe(1950, now + 800) == 0, "three samples and elapsed time accepted");
        check(edge.observe(1050, now + 1400) == -1, "input gap resets baseline");
        edge.observe(1050, now + 1500);
        check(edge.observe(1050, now + 1600) == -1, "recovered held position does not replay");
        check(edge.observe(1800, now + 1700) == -1, "invalid position clears baseline");
        edge.observe(1950, now + 1800);
        edge.observe(1950, now + 1900);
        check(edge.observe(1950, now + 2000) == -1, "recovery from invalid value passive");
        check(G30FlightInput::enablePose(1500, 1500, 1050, 1500, false, true),
              "stabilized disarmed low throttle allowed");
        check(!G30FlightInput::enablePose(1500, 1500, 1050, 1500, false, false), "other modes low throttle rejected");
        check(!G30FlightInput::enablePose(1500, 1500, 1050, 1500, true, true),
              "armed recovery requires centered throttle");
        check(G30FlightInput::enablePose(1500, 1500, 1500, 1500, true, false), "centered recovery allowed");
        check(G30FlightInput::map(1050, 1500, 1500, 1500).roll == -1, "left roll regression");
        check(G30FlightInput::wireThrust(0, false) == 0, "standard minimum throttle preserved");
        check(G30FlightInput::wireThrust(0.5f, false) == 0.5f, "standard center throttle preserved");
        check(G30FlightInput::wireThrust(1, false) == 1, "standard maximum throttle preserved");
        check(G30FlightInput::wireThrust(0, true) == -1, "ACFly minimum uses signed throttle");
        check(G30FlightInput::wireThrust(0.5f, true) == 0, "ACFly center uses zero signed throttle");
        check(G30FlightInput::wireThrust(1, true) == 1, "ACFly maximum signed throttle");
        G30MechanismSimulation mechanism;
        check(!mechanism.enable(false, 1500, 1500, 1), "mechanism requires valid input");
        check(!mechanism.enable(true, 1950, 1500, 1), "clamp must center to enable");
        check(!mechanism.enable(true, 1500, 1050, 1), "wheel must center to enable");
        check(mechanism.enable(true, 1500, 1500, 1), "mechanism enabled at neutral");
        std::int64_t tick = 0;
        auto sample = [&](int a, int b, int clamp, int wheel, int delta = 100) {
            tick += delta;
            mechanism.feed(true, 1, a, b, clamp, wheel, tick);
        };
        sample(1950, 1050, 1500, 1500);
        check(mechanism.ratchetTarget[0] == -1 && mechanism.ratchetTarget[1] == -1,
              "latched button startup is passive");
        sample(1050, 1950, 1500, 1500);
        check(mechanism.ratchetTarget[0] == 0 && mechanism.ratchetTarget[1] == 1,
              "click changes both independent targets");
        check(mechanism.ratchet[0] == -1, "target does not immediately imply feedback");
        for (int i = 0; i < 4; ++i)
            sample(1050, 1950, 1500, 1500);
        check(mechanism.ratchet[0] == 0 && mechanism.ratchet[1] == 1, "simulated feedback follows click");
        sample(1050, 1950, 1500, 1950);
        check(mechanism.wheelActual == 0, "wheel blocked before bearing and clamp readiness");
        for (int i = 0; i < 40; ++i)
            sample(1050, 1950, 1950, 1500);
        check(mechanism.front == 100 && mechanism.rear == 100, "CH14 drives both clamp positions with limits");
        sample(1050, 1950, 1500, 1500);
        check(mechanism.front == 100, "neutral holds clamp position");
        mechanism.scenario(true, true);
        sample(1050, 1950, 1500, 1950);
        check(mechanism.wheelActual == 0, "new walking permission requires wheel neutral");
        sample(1050, 1950, 1500, 1500);
        sample(1050, 1950, 1500, 1950);
        check(mechanism.wheelActual == 1, "forward wheel demand after authorization");
        sample(1050, 1950, 1500, 1050);
        check(mechanism.wheelActual == -1, "reverse wheel demand");
        sample(1050, 1950, 1500, 1500);
        check(mechanism.wheelActual == 0, "neutral stops wheel");
        sample(1050, 1950, 1500, 1950);
        mechanism.scenario(false, true);
        check(mechanism.wheelActual == 0 && mechanism.front == 100, "bearing loss stops wheel and holds clamp");
        mechanism.scenario(true, true);
        sample(1050, 1950, 1500, 1500);
        for (int i = 0; i < 5; ++i)
            sample(1050, 1950, 1050, 1950);
        check(mechanism.front < 90 && mechanism.wheelActual == 0, "opening below ready threshold stops wheel");
        const auto held = mechanism.front;
        mechanism.stop("disabled");
        sample(1950, 1050, 1950, 1950);
        check(!mechanism.enabled && mechanism.front == held && mechanism.wheelActual == 0,
              "disabled input cannot move mechanisms");
        check(mechanism.enable(true, 1500, 1500, 1), "explicit mechanism restart");
        sample(1950, 1050, 1500, 1500);
        check(mechanism.ratchetTarget[0] == 0 && mechanism.ratchetTarget[1] == 1,
              "restart does not replay latched buttons");
        mechanism.feed(false, 1, 1950, 1050, 1500, 1500, ++tick);
        check(!mechanism.enabled, "invalid input disables mechanism");
        mechanism.enable(true, 1500, 1500, 1);
        mechanism.feed(true, 2, 1950, 1050, 1500, 1500, ++tick);
        check(!mechanism.enabled, "SDK session change disables mechanism");
        mechanism.enable(true, 1500, 1500, 1);
        sample(1950, 1050, 1500, 1500);
        mechanism.injectFault();
        check(mechanism.fault && !mechanism.enabled && mechanism.front == held, "fault preserves clamp and disables");
        check(!mechanism.enable(true, 1500, 1500, 1), "fault requires reset");
        mechanism.resetFault();
        check(!mechanism.enabled && !mechanism.fault, "reset does not reenable");
        mechanism.enable(true, 1500, 1500, 1);
        sample(1950, 1050, 1500, 1500);
        mechanism.timeout = true;
        sample(1050, 1050, 1500, 1500);
        for (int i = 0; i < 13; ++i)
            sample(1050, 1050, 1500, 1500);
        check(mechanism.fault && !mechanism.enabled, "ratchet feedback timeout faults");
        mechanism.resetFault();
        mechanism.enable(true, 1500, 1500, 1);
        sample(1050, 1050, 1500, 1500);
        for (int i = 0; i < 13; ++i)
            sample(1050, 1050, 1950, 1500);
        check(mechanism.fault && mechanism.front == held, "clamp feedback timeout holds position and faults");
        mechanism.resetFault();
        mechanism.enable(true, 1500, 1500, 1);
        sample(1050, 1050, 1500, 1500);
        sample(1050, 1050, 1950, 1500);
        check(!mechanism.fault, "reset clears old timeout clock");
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

#ifdef G30_CONTROL_STANDALONE
int main()
{
    std::string error;
    int checks = 0;
    if (!runControlLogic(error, checks)) {
        std::cerr << error << '\n';
        return 1;
    }
    std::cout << checks << " flight control and mechanism simulation checks passed\n";
}
#else
void G30ControlLogicTest::_transactionsAndSwitchIntents()
{
    std::string error;
    int checks = 0;
    const bool passed = runControlLogic(error, checks);
    QVERIFY2(passed, error.c_str());
}
UT_REGISTER_TEST(G30ControlLogicTest, TestLabel::Unit)
#endif
