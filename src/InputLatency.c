// Equinox extension: input latency marks (see LI_FF_INPUT_LATENCY_MARKS in Limelight.h).
//
// Right after a gamepad packet goes out, at most every MARK_INTERVAL_US, the client sends a mark on the
// same control channel: the time it was sent. The host echoes it back with the first frame the game
// presented after the mark arrived, how long it waited for it and how long it took to send it. The app
// gets that and adds the network, decoding and display.

#include "Limelight-internal.h"

#define MARK_INTERVAL_US 100000

static uint64_t lastMarkUs;

// Called by the input thread after a gamepad packet was sent
void sendInputLatencyMark(uint8_t channelId) {
    uint64_t now;

    if (!(SunshineFeatureFlags & LI_FF_INPUT_LATENCY_MARKS)) {
        return;
    }

    now = PltGetMicroseconds();
    if (lastMarkUs != 0 && now - lastMarkUs < MARK_INTERVAL_US) {
        return;
    }

    if (sendInputLatencyMarkOnControlStream(now, channelId) == 0) {
        lastMarkUs = now;
    }
}

// Called by the control receive thread with the payload of an SS_INPUT_LATENCY_REPORT_PTYPE message
void handleInputLatencyReport(char* payload, int length) {
    BYTE_BUFFER bb;
    uint64_t markSentUs;
    uint32_t frameNumber, hostWaitUs, hostSendUs;

    if (length < 20) {
        return;
    }

    BbInitializeWrappedBuffer(&bb, payload, 0, length, BYTE_ORDER_LITTLE);
    BbGet64(&bb, &markSentUs);
    BbGet32(&bb, &frameNumber);
    BbGet32(&bb, &hostWaitUs);
    BbGet32(&bb, &hostSendUs);

    ListenerCallbacks.inputLatencyReport(frameNumber, markSentUs, hostWaitUs, hostSendUs);
}
