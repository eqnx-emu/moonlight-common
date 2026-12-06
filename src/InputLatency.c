// Equinox extension: input latency marks (see LI_FF_INPUT_LATENCY_MARKS in Limelight.h).
//
// Right after a gamepad packet goes out, at most every MARK_INTERVAL_US, the client sends a mark with a
// sequence number on the same control channel. The host answers with the first frame the game presented
// after the mark arrived, how long it waited for it and how long it took to send it. The app gets that
// with the time the mark was sent and adds the network, decoding and display.

#include "Limelight-internal.h"

#define MARK_INTERVAL_US 100000
#define MARK_HISTORY 32

typedef struct _SENT_MARK {
    uint32_t seq;
    uint64_t sentUs;
} SENT_MARK;

static uint32_t nextMarkSeq = 1;
static uint64_t lastMarkUs;
static SENT_MARK sentMarks[MARK_HISTORY];

// Called by the input thread after a gamepad packet was sent
void sendInputLatencyMark(uint8_t channelId) {
    uint64_t now;
    uint32_t seq;
    SENT_MARK* mark;

    if (!(SunshineFeatureFlags & LI_FF_INPUT_LATENCY_MARKS)) {
        return;
    }

    now = PltGetMicroseconds();
    if (lastMarkUs != 0 && now - lastMarkUs < MARK_INTERVAL_US) {
        return;
    }

    seq = nextMarkSeq++;
    mark = &sentMarks[seq % MARK_HISTORY];
    mark->sentUs = now;
    mark->seq = seq;

    if (sendInputLatencyMarkOnControlStream(seq, channelId) == 0) {
        lastMarkUs = now;
    }
}

// Called by the control receive thread with the payload of an SS_INPUT_LATENCY_REPORT_PTYPE message
void handleInputLatencyReport(char* payload, int length) {
    BYTE_BUFFER bb;
    uint32_t seq, frameNumber, hostWaitUs, hostSendUs;
    SENT_MARK mark;

    if (length < 16) {
        return;
    }

    BbInitializeWrappedBuffer(&bb, payload, 0, length, BYTE_ORDER_LITTLE);
    BbGet32(&bb, &seq);
    BbGet32(&bb, &frameNumber);
    BbGet32(&bb, &hostWaitUs);
    BbGet32(&bb, &hostSendUs);

    // A mark older than the history has been overwritten
    mark = sentMarks[seq % MARK_HISTORY];
    if (mark.seq != seq) {
        return;
    }

    ListenerCallbacks.inputLatencyReport(frameNumber, mark.sentUs, hostWaitUs, hostSendUs);
}
