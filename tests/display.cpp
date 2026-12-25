#include "../fx.cpp"
#include "../display.cpp"
#include <cstdio>

using namespace opxy;
using namespace vibe::alpine;
static i32 mem[vibe::used_words], l[64], r[64], p[8];
static u32 words[122];
static vibe::State s;
static vibe::Frame frame;

static i32 opt(unsigned i) {
    return static_cast<i32>((static_cast<unsigned long long>(2*i+1)*2147483647u)/8);
}
static int fail(const char* message) {
    puts(message);
    return 1;
}

int main() {
    vibe::initialize(s);
    p[3] = opt(2);
    p[4] = 536870911;
    AudioContext ctx(14,words,122);
    for (int b = 0; b < 600; ++b) {
        for (int i = 0; i < 64; ++i)
            l[i] = r[i] = ((b*64+i)/80%2 ? 1 : -1)*268435456;
        vibe::process(s,{mem,vibe::used_words},{1200,0,true},l,r,p,ctx);
    }
    bool nonzero = false;
    for (int i = 0; i < 120; ++i) nonzero |= words[i] != 0;
    if (!nonzero || words[120] < 1323 || words[121] != 1)
        return fail("Recording telemetry missing");

    vibe::DisplayState ds = {};
    vibe::display_reset(ds);
    draw::TelemetryInput in = {};
    in.audio_count = 122;
    for (int i = 0; i < 122; ++i) in.audio_words[i] = words[i];
    for (int i = 0; i < 8; ++i) in.slots[i] = p[i];
    for (int i = 0; i < 4; ++i) in.shown[i] = i;
    auto render = [&]() {
        vibe::display(ds,opxy::EffectScreenInput{in, false, opxy::ScreenAudio::read<2>(in), {}, {}},frame);
        return draw::valid(frame);
    };
    const auto* node = frame.nodes;
    if (!render() || node[bars].shade != red || node[bars].paint == opxy::draw::Paint::hidden ||
        node[bars+2].y-node[bars+1].y < 10*unit || node[baseline].shade != red_line)
        return fail("Recorded audio is missing or not red");
    p[3] = opt(3);
    for (int i = 0; i < 64; ++i) l[i] = r[i] = 0;
    vibe::process(s,{mem,vibe::used_words},{1200,0,true},l,r,p,ctx);
    if (words[121]) return fail("Hold marked recording");
    in.slots[3] = p[3];
    in.audio_words[121] = words[121];
    if (!render() || node[bars].shade != white || node[icons+7].paint == opxy::draw::Paint::hidden)
        return fail("Held waveform or hand missing");

    in.reduced_motion = 1;
    for (int page = 0; page < 2; ++page) {
        for (int j = 0; j < 4; ++j) in.shown[j] = page*4+j;
        i32 previous = 0;
        for (int speed = 0; speed <= 100; ++speed) {
            in.slots[1] = static_cast<i32>(2147483647LL*speed/100);
            if (!render() || node[disc].x < previous) return fail("Invalid sky transition");
            previous = node[disc].x;
            if (speed <= 10 && (previous != 160*unit || node[ridge].paint != opxy::draw::Paint::hidden ||
                                node[shadow].paint == opxy::draw::Paint::hidden)) return fail("Night sky");
            if (speed >= 90 && (previous != 308*unit || node[ridge].paint == opxy::draw::Paint::hidden ||
                                node[shadow].paint != opxy::draw::Paint::hidden)) return fail("Day sky");
            const auto t = sweep(in.slots[4*page+1],1350);
            if (node[knobs+1].b != t.sin || node[knobs+1].a != t.cos)
                return fail("Wrong knob page");
        }
    }
    in.slots[7] = 2147483647;
    in.slots[3] = opt(1);
    in.audio_words[120] = 1;
    in.audio_words[0] = 10000;
    in.audio_words[1] = 1000000;
    in.audio_words[121] = 1;
    if (!render() || node[bars+3].paint != opxy::draw::Paint::hidden || node[bars+2].y-node[bars+1].y < 30*unit ||
        node[cursor].x != 412*unit || node[icons+2].paint == opxy::draw::Paint::hidden)
        return fail("Partial tape, length cursor or Auto icon");
    in.slots[3] = opt(0);
    if (!render() || node[icons].paint == opxy::draw::Paint::hidden || node[baseline].shade == red_line)
        return fail("Off state");
    for (u32 i = bars; i < cursor; ++i)
        if (node[i].paint != opxy::draw::Paint::hidden) return fail("Stale bars after Off");
    return 0;
}
