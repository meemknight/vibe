#include "display.h"

namespace vibe {
namespace alpine {
using namespace opxy;
using namespace opxy::draw;

enum : u32 {
    disc = 24, shadow = 25, ridge = 26, baseline = 33,
    bars = 34, cursor = 214, icons = 215, knobs = 223,
    white = 12, red = 13, red_line = 14
};

// page_header writes ordinary Node transforms. Share its text buffers directly
// with the affine frame and convert only the eight header rectangles.
struct HeaderView {
    static const u32 node_count = 8, text_count = 16;
    Node nodes[node_count];
    Text (&texts)[text_count];
    char (&header)[page_controls][header_capacity];
};

inline void controls(DisplayState& state, const opxy::EffectScreenInput& input, Frame& frame,
                     u32 mode, u32 fx) {
    const char* const titles[] = {"Vibe Prm","Loop Spd","Fragment","Looper",
                                  "Vibe","Loop Vol","Spread","Length"};
    const char* const loop[] = {"off","auto","dub","hold"};
    const char* const effect[] = {"rev","dly","grab","phase","flang","chor"};
    char values[8][header_capacity];
    for (u32 i = 0; i < 8; ++i) header_amount(values[i], header_capacity, input.slots()[i]);
    copy(values[3], header_capacity, loop[mode]);
    copy(values[4], header_capacity, effect[fx]);
    HeaderView view = {{}, frame.texts, frame.header};
    page_header(state.header, input, view, titles, values, 0);
    for (u32 i = 0; i < 8; ++i) affine(frame, i, matrix(view.nodes[i]));

    const i32 centers[] = {91,190,290,389};
    for (u32 j = 0; j < 4; ++j) {
        const u32 slot = state.header.page * 4 + j;
        // Put the first and last detents at the physical ends of the dial.
        const Turn t = slot == 3 ? rotation(900 * static_cast<i32>(mode) - 1350)
                     : slot == 4 ? rotation(540 * static_cast<i32>(fx) - 1350)
                                 : sweep(input.slots()[slot], 1350);
        affine(frame, knobs + j, {t.cos, t.sin, -t.sin, t.cos, centers[j]*unit, 171*unit});
    }
}

// Smoothstep in Q10. All motion is tied to Loop Speed, including on page two.
inline i32 ramp(i32 x, i32 lo, i32 hi) {
    if (x <= lo) return 0;
    if (x >= hi) return unit;
    const i32 t = (x-lo)*unit/(hi-lo);
    return ((t*t)>>10)*(3*unit-2*t)>>10;
}

inline void fade(Frame& frame, u32 id, i32 brightness, i32 amount, i32 height = unit) {
    const i32 level = (brightness*amount + unit/2) >> 10;
    if (!level) { conceal(frame, id); return; }
    affine(frame, id, {unit,0,0,height,0,96*(unit-height)}, level-1, opxy::draw::Paint::fill_and_stroke);
}

inline void sky(Frame& frame, i32 speed) {
    const i32 percent = ((speed >> 10)*100 + (1<<20)) >> 21;
    const i32 day = clamp(percent-10, 0, 80)*unit/80;
    const i32 night = unit-ramp(day,0,737);
    fade(frame,8,5,night);
    fade(frame,9,10,night);
    const i32 star_end[] = {492,860,737,430};
    for (u32 i = 0; i < 4; ++i)
        fade(frame,10+i,i == 3 ? 9 : 13,unit-ramp(day,61,star_end[i]));
    for (u32 i = 14; i < 24; ++i) fade(frame,i,7,night);

    const i32 light = ramp(day,0,unit);
    const i32 phase = ramp(day,0,860);
    const i32 x = 160*unit + 148*day;
    const i32 y = 77*unit - day - sine(1800*day/unit)*58/10;
    const i32 radius = 16*unit - 5*light;
    const i32 scale = radius/16;
    affine(frame,disc,{scale,0,0,scale,x,y},light < unit/2 ? 8 : 9,opxy::draw::Paint::fill_and_stroke);
    if (phase == unit) conceal(frame,shadow);
    else {
        const i32 shift = radius*(320 + 3*phase/2)/unit;
        const i32 size = scale*13/16;
        affine(frame,shadow,{size,0,0,size,x-shift,y-3*unit});
    }

    // The silhouette masks the lower part of the sun as the peaks rise.
    const i32 height = 184 + 840*ramp(day,0,973)/unit;
    if (day) affine(frame,ridge,{unit,0,0,height,0,96*(unit-height)});
    else conceal(frame,ridge);
    fade(frame,27,9,ramp(day,0,819),height);
    const i32 detail = ramp(day,195,963);
    fade(frame,28,5,detail,height);
    fade(frame,29,5,detail,height);
    fade(frame,30,3,detail,height);
    const i32 glint = ramp(day,532,unit);
    fade(frame,31,10,glint);
    fade(frame,32,5,glint);
}

inline void waveform(const opxy::EffectScreenInput& input, Frame& frame, u32 mode) {
    const bool ready = mode && input.audio.words.size() >= 122;
    const u32 count = ready ? input.audio.words[120] : 0;
    const bool recording = ready && input.audio.words[121];
    const u32 paint = recording ? red : white;
    affine(frame,baseline,{unit,0,0,unit,0,0},recording ? red_line : 6,opxy::draw::Paint::fill_and_stroke);

    // Combine pairs of peak bins, ignoring the unwritten half of a partial pair.
    u32 peak[60] = {};
    u32 largest = 64;
    for (u32 i = 0; i < 120 && i*33076/120 < count; ++i) {
        const u32 sample = input.audio.words[i];
        if (sample > peak[i/2]) peak[i/2] = sample;
        if (sample > largest) largest = sample;
    }
    const u32 gain = 37 + (static_cast<u32>(input.slots()[5]) >> 16)*13/32767;
    for (u32 i = 0; i < 60; ++i) {
        const u32 id = bars + 3*i;
        if (!peak[i]) {
            for (u32 j = 0; j < 3; ++j) conceal(frame,id+j);
            continue;
        }
        // Only stretch the body. The two circular ends retain a 2 px radius.
        const i32 x = 68*unit + (2*i+1)*344*unit/120;
        const i32 h = static_cast<i32>((peak[i]*gain + largest/2)/largest);
        const i32 half = h > 4 ? (h-4)*unit/2 : 0;
        const i32 y = 101*unit;
        if (half) {
            affine(frame,id,{unit,0,0,half/2,x,y},paint,opxy::draw::Paint::fill_and_stroke);
            affine(frame,id+2,{unit,0,0,unit,x,y+half},paint,opxy::draw::Paint::fill_and_stroke);
        } else {
            conceal(frame,id);
            conceal(frame,id+2);
        }
        affine(frame,id+1,{unit,0,0,h < 4 ? 3*unit/4 : unit,x,y-half},paint,opxy::draw::Paint::fill_and_stroke);
    }
    const i32 length = 662 + (input.slots()[7] >> 16)*32414/32767;
    const i32 end = 68*unit + (length*344*128/33076)*8;
    affine(frame,cursor,{unit,0,0,unit,end,129*unit});
    const u32 owner[] = {0,0,1,1,1,2,2,3};
    for (u32 i = 0; i < 8; ++i) {
        if (mode == owner[i]) affine(frame,icons+i,{unit,0,0,unit,402*unit,72*unit});
        else conceal(frame,icons+i);
    }
}
} // namespace alpine

inline void display_reset(DisplayState& state) { state.header.reset(); }
inline void display(DisplayState& state, const opxy::EffectScreenInput& input, Frame& frame) {
    const opxy::u32 mode = (static_cast<opxy::u32>(input.slots()[3]) >> 16)*4 >> 15;
    const opxy::u32 fx = (static_cast<opxy::u32>(input.slots()[4]) >> 16)*6 >> 15;
    alpine::controls(state,input,frame,mode,fx);
    alpine::sky(frame,input.slots()[1]);
    alpine::waveform(input,frame,mode);
}
}
