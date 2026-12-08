// The window's presents timed to the display: each buffer carries the time it is to be shown
// (EGL_ANDROID_presentation_time), on the display's vsync grid (display_vsync.cpp's Choreographer samples), so that a
// game held to an FPS limit below the refresh rate is shown for an even number of vsyncs a frame. Queued as soon as
// drawn, the buffers of a 30 FPS game on a 60 Hz screen landed on either side of a vsync as the frames' times varied,
// and were shown for 16 and 50 ms in turn instead of 33.
//
// Only for a limit that is a whole fraction of the refresh rate (30 or 20 on 60 Hz; 60, 40 or 30 on 120 Hz). The slot
// of a buffer with a new game frame: the last one's plus the limit's whole vsyncs (n of them: 2 at 30 on 60 Hz), unless
// that is too soon for this buffer, then the first slot that is not (the slots move a period later: that frame is shown
// a vsync late, once). Too soon: less than the margin from now. The margin is what SurfaceFlinger needs: the display's
// presentation deadline (Display.getPresentationDeadlineNanos: a buffer to be shown at a vsync must be queued that long
// before it; 28.6 ms on a Moto g06 at 60 Hz, 16.7 on the Anbernic, 9.3 on the Galaxy at 120) and 4 ms more for the
// window's own drawing (2 ms more left the Anbernic at 30 FPS with a buffer a vsync late every 15 s). It was two periods
// everywhere: a period more than the Anbernic needs. A buffer that still reaches the screen later than its slot (its
// present time, EGL_ANDROID_get_frame_timestamps) a second time within 30 s raises the margin by 2 ms for good (up to
// three periods). A buffer with no new frame (the touch screen's picture, a menu) goes into the latest slot taken, or
// the first free one. The time given is half a period before the slot's vsync: SurfaceFlinger shows a buffer at the
// first vsync not before its time, so the grid may be off by up to that much.
//
// The slots never move earlier by themselves (that would show a frame for a vsync less): the game's frames move later
// instead, the phase below, so that they come just in time for them. Before, the slots moved a period earlier after 2
// to 32 s with every frame a whole period early, and kept the worst frame's lateness meanwhile: a Moto g06 at 30 FPS
// showed its frames six or seven vsyncs after they read the controls where four or five sufficed.
//
// MH4U_PRESENT_TIME=0: no time given (each buffer shown at the first vsync after it is ready, as before).
// MH4U_PRESENT_MARGIN=<us>: a fixed margin instead. MH4U_PHASE=0: the game's VBlank stays where MH4U_VBLANK_LOCK puts it
// (0: on the display's vsync), and the slots move earlier as before.
#include "present_pacing.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <android/log.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "mh4n/pacing_trace.h"

namespace {

using PresentationTime = EGLBoolean (*)(EGLDisplay, EGLSurface, EGLnsecsANDROID);
using NextFrameId = EGLBoolean (*)(EGLDisplay, EGLSurface, EGLuint64KHR*);
using FrameTimestamps = EGLBoolean (*)(EGLDisplay, EGLSurface, EGLuint64KHR, EGLint, const EGLint*, EGLnsecsANDROID*);
constexpr EGLint kTimestamps = 0x3430;          // EGL_TIMESTAMPS_ANDROID
constexpr EGLint kDisplayPresentTime = 0x343A;  // EGL_DISPLAY_PRESENT_TIME_ANDROID

int64_t NowNs() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000000000 + ts.tv_nsec;
}

struct Pacer {
    int64_t last_slot = 0;        // the vsync of the latest buffer given a time
    int64_t last_frame_slot = 0;  // the vsync of the latest buffer with a new game frame
    int64_t run_since = 0;        // since when every new frame came a whole period early (0: the last one did not)
    int64_t moved_at = 0;         // when the slots last moved earlier
    int64_t window = 2000000000;  // how long they must have been early for that
    bool anew = false;            // the next new frame starts the cadence again (after a hitch)
    double frac = 0;              // (fractional cadence) the part of a vsync carried over the last frames
    std::int64_t last_frame_at = 0;  // (1.1.1) the last new game frame's time, for the measured rate
    std::int64_t ema_ns = 0;         // (1.1.1) the game frames' interval, a slow average of it
};
Pacer g_pacer;
bool g_active = false;  // the last present was paced (a limit of n >= 2 vsyncs a frame)
std::atomic<int> g_told_n{0};  // the vsyncs a game frame of the last present (1: shown when ready; 0: none yet), for the minute's line
int g_cadence = 1;      // (frame generation) the vsyncs a game frame took at the last present
int g_follow = 0;       // (frame generation) the next new frame's buffer goes this many vsyncs after the last one
double g_frac_step = 0;  // (fractional cadence) the part of a vsync over the cadence's n: 0 the cadence is whole

int64_t (*g_deadline_query)() = nullptr;

// The buffers queued lately: their frame ids (EGL_ANDROID_get_frame_timestamps), when they were queued, their slots
struct Sent {
    EGLuint64KHR id = 0;
    int64_t queued = 0;
    int64_t slot = 0;  // 0: no time given
    int64_t period = 0;
};
constexpr int kSent = 16;
Sent g_sent[kSent];
int g_sent_next = 0;

int64_t g_margin = 0;         // the margin in force (0: not worked out yet)
int64_t g_margin_period = 0;  // the period it was worked out for
int64_t g_margin_set_at = 0;  // when it was worked out
int64_t g_last_late = 0;      // when a buffer last came later than its slot

// The phase: how much later than the display's vsync the game's VBlank (and so its frames) start, moved later while
// every frame of the last seconds would have made its slot with room to spare
struct Phase {
    int64_t base = -1;    // the VBlank's offset at the start (MH4U_VBLANK_LOCK)
    int64_t shift = 0;    // added to it, modulo the period
    int64_t slack[600] = {};  // the last frames' slack, as it would be at the present shift
    int count = 0;        // frames noted (up to 600 kept)
    int since = 0;        // frames since the last move or the last frame that missed its slot
};
Phase g_phase;

}  // namespace

void present_pacing_set_deadline_query(int64_t (*query)()) { g_deadline_query = query; }

extern "C" int present_pacing_vsyncs(void) { return g_told_n.load(std::memory_order_relaxed); }
extern "C" int present_pacing_game_vblanks(void) { return mh4n::pacing::g_frame_vblanks.load(std::memory_order_relaxed); }

bool present_pacing_frame_pending() {
    return g_active && g_pacer.last_frame_slot > NowNs();
}

int present_pacing_cadence() { return g_active ? g_cadence : 1; }

void present_pacing_follow(int vsyncs) { g_follow = vsyncs; }

void present_pacing_before_present(bool new_frame, float fps_cap) {
    static const bool on = [] {
        const char* v = std::getenv("MH4U_PRESENT_TIME");
        return !(v != nullptr && std::strcmp(v, "0") == 0);
    }();
    static const PresentationTime set_time =
        on ? reinterpret_cast<PresentationTime>(eglGetProcAddress("eglPresentationTimeANDROID")) : nullptr;
    const int follow = g_follow;  // (frame generation: for this present only)
    g_follow = 0;
    EGLDisplay display = eglGetCurrentDisplay();
    EGLSurface surface = eglGetCurrentSurface(EGL_DRAW);
    if (display == EGL_NO_DISPLAY || surface == EGL_NO_SURFACE) {
        return;
    }
    const int64_t now = NowNs();
    const int64_t period = static_cast<int64_t>(mh4n::pacing::g_display_period_ns.load(std::memory_order_relaxed));
    const int64_t vsync = static_cast<int64_t>(mh4n::pacing::g_display_vsync_ns.load(std::memory_order_relaxed));

    // When the buffers sent lately reached the screen (EGL_ANDROID_get_frame_timestamps): one that came later than its
    // slot raises the margin; each is marked in the pacing trace
    static NextFrameId next_id = nullptr;
    static FrameTimestamps timestamps = nullptr;
    static EGLSurface timed_surface = EGL_NO_SURFACE;
    static int timestamps_broken = 0;  // (1.1.2) the calls that failed in a row (this driver: never worked)
    if (surface != timed_surface) {
        timed_surface = surface;
        timestamps_broken = 0;
        const char* ext = eglQueryString(display, EGL_EXTENSIONS);
        if (ext != nullptr && std::strstr(ext, "EGL_ANDROID_get_frame_timestamps") != nullptr &&
            eglSurfaceAttrib(display, surface, kTimestamps, EGL_TRUE) == EGL_TRUE) {
            next_id = reinterpret_cast<NextFrameId>(eglGetProcAddress("eglGetNextFrameIdANDROID"));
            timestamps = reinterpret_cast<FrameTimestamps>(eglGetProcAddress("eglGetFrameTimestampsANDROID"));
        } else {
            next_id = nullptr;
            timestamps = nullptr;
        }
        for (Sent& s : g_sent) s = Sent{};
    }
    if (timestamps != nullptr && timestamps_broken < 8) {
        for (Sent& s : g_sent) {
            if (s.id == 0 || now - s.queued < 3 * std::max<int64_t>(s.period, 8000000)) continue;
            const EGLint what[] = {kDisplayPresentTime};
            EGLnsecsANDROID shown = 0;
            // (1.2.7) the pointer read again at the call: the failure path below nulls it while this loop
            // still walks the ring - a re-read between the guard and here must not reach the call.
            const EGLBoolean got = timestamps != nullptr ? timestamps(display, surface, s.id, 1, what, &shown)
                                                         : EGL_FALSE;
            if (got != EGL_TRUE) {  // (1.1.2: the G99's Mali driver answers EGL_BAD_ACCESS to every call - 268 in the
                // player's log, one every second or two, none ever worked: after 8 in a row the lateness feedback is
                // given up for this surface, the margin stays at the display's own deadline + 2 ms)
                if (++timestamps_broken >= 8) {
                    next_id = nullptr, timestamps = nullptr;
                    __android_log_print(ANDROID_LOG_INFO, "MH4U",
                                        "present: the timestamps query failed %d times: the margin stays at %.1f ms",
                                        timestamps_broken, static_cast<double>(g_margin) / 1e6);
                    // (1.2.7) DONE with the ring: the loop's guard held the pointer in a register only at its top -
                    // the body re-reads the global for every remaining entry, and this Mali's driver failed the query
                    // every frame (EGL_BAD_ACCESS, the X6882's log), so the ninth entry called the null that the
                    // eighth had just written: SIGSEGV, pc 0, two minutes into every session (1.2.6's crash). The
                    // break ends the walk; the guard above is false from the next present on.
                    break;
                }
                s.id = 0;
                continue;
            }
            timestamps_broken = 0;
            if (shown == -2 /* EGL_TIMESTAMP_PENDING_ANDROID */ && now - s.queued < 500000000) continue;
            if (shown > 0) {
                mh4n::pacing::MarkAt(mh4n::pacing::kAppShown, static_cast<std::uint32_t>((shown - s.queued) / 1000),
                                     static_cast<std::uint64_t>(shown));
                // (not in the first 10 s of a margin, a load's time; and a second time within 10 s: a GPU's hitch alone
                // makes one buffer late whatever the margin)
                const bool late = s.slot != 0 && shown > s.slot + s.period / 2;
                const bool again = late && g_last_late != 0 && now - g_last_late < 30000000000LL;
                if (late) g_last_late = now;
                if (again && now - g_margin_set_at > 10000000000LL && g_margin != 0 && g_margin < 3 * s.period) {
                    g_last_late = 0;
                    // (1.1.2) the margin never over the cadence: a raised margin past it makes every frame too late
                    // for its own cadence (the G99's log: the margin 25.1 ms of a 3-period cap against a 2-vsync
                    // 16.7 ms cadence - every frame late, the slots slipped a period each, the game at 30 to 40 where
                    // 60 was asked). The cap is the smaller of the 3-period one and (the cadence's periods - 2 ms).
                    // (1.2.6) at n = 1 the cap is ONE period less the 2 ms: a 3-period margin against buffers shown
                    // when they come (no cadence to be late for) only ever queued them into slots a period or two
                    // later than they were ready - pure latency, the "laggy frame drops" of a game just under its
                    // cap. One period is all SurfaceFlinger is owed at the display's own rate.
                    const int64_t n_known = g_told_n.load(std::memory_order_relaxed);  // the last present's cadence
                    const int64_t cap = n_known >= 2 ? std::max<int64_t>(s.period, n_known * s.period - 2000000)
                                                     : std::max<int64_t>(s.period / 2, s.period - 2000000);
                    g_margin = std::min(g_margin + 2000000, std::min(cap, 3 * s.period));
                    mh4n::pacing::Mark(mh4n::pacing::kAppMargin, static_cast<std::uint32_t>(g_margin / 1000));
                    __android_log_print(ANDROID_LOG_INFO, "MH4U", "present: a buffer %.1f ms late, the margin is now %.1f ms",
                                        static_cast<double>(shown - s.slot) / 1e6, static_cast<double>(g_margin) / 1e6);
                }
            }
            s.id = 0;
        }
    }
    Sent* sent = nullptr;
    if (next_id != nullptr) {
        EGLuint64KHR id = 0;
        if (next_id(display, surface, &id) == EGL_TRUE) {
            sent = &g_sent[g_sent_next];
            g_sent_next = (g_sent_next + 1) % kSent;
            *sent = Sent{id, now, 0, period};
        }
    }

    if (new_frame) {  // (1.1.1) the game's own rate: a slow average of its new frames' intervals
        // (1.1.2) an outlier does not move it: a load's hitch (a frame twice over the cadence) drops out of the average
        // whole, and a burst frame a few frames after it (the game catching up) does not either - the G99's log had the
        // cadence flapping 2, 3 and 4 vsyncs every few seconds off such single frames. Only an interval near the average
        // (or near the cap, the rate it settles at) moves it; a run of intervals unlike the average resets it, for the
        // rate really has changed (the game found a heavier scene).
        Pacer& p0 = g_pacer;
        const std::int64_t dt = p0.last_frame_at != 0 ? now - p0.last_frame_at : 0;
        if (dt > 1000000 && dt < 200000000) {
            const std::int64_t near = p0.ema_ns != 0 ? p0.ema_ns : (fps_cap > 0 ? static_cast<std::int64_t>(1e9 / fps_cap) : 0);
            if (near == 0 || std::llabs(dt - near) <= near / 3 || (fps_cap > 0 && std::llabs(dt - static_cast<std::int64_t>(1e9 / fps_cap)) <= static_cast<std::int64_t>(1e9 / fps_cap) / 3))
                p0.ema_ns = p0.ema_ns != 0 ? p0.ema_ns - p0.ema_ns / 10 + dt / 10 : dt;
        }
        p0.last_frame_at = now;
    }
    g_active = false;
    if (set_time == nullptr || period <= 0 || vsync <= 0) {
        g_told_n.store(1, std::memory_order_relaxed);
        return;  // (the display's vsync not sampled yet: the buffer is shown when ready)
    }
    // the margin: the display's presentation deadline and 2 ms (MH4U_PRESENT_MARGIN=<us>: that), worked out again when
    // the display's rate changes
    static const int64_t margin_env = [] {
        const char* v = std::getenv("MH4U_PRESENT_MARGIN");
        return v != nullptr ? static_cast<int64_t>(std::atoll(v)) * 1000 : int64_t{-1};
    }();
    if (g_margin == 0 || std::llabs(period - g_margin_period) > period / 20) {
        g_margin_period = period;
        g_margin_set_at = now;
        const int64_t deadline = g_deadline_query != nullptr ? g_deadline_query() : 0;
        g_margin = margin_env >= 0 ? margin_env
                   : deadline > 0  ? std::clamp<int64_t>(deadline + 4000000, period / 2, 3 * period)
                                   : 2 * period;
        mh4n::pacing::Mark(mh4n::pacing::kAppMargin, static_cast<std::uint32_t>(g_margin / 1000));
        __android_log_print(ANDROID_LOG_INFO, "MH4U", "present: period %.2f ms, presentation deadline %.1f ms, margin %.1f ms",
                            static_cast<double>(period) / 1e6, static_cast<double>(deadline) / 1e6,
                            static_cast<double>(g_margin) / 1e6);
    }
    const int64_t margin = g_margin;
    // the vsyncs a frame takes: as the hooks pace the frames on the VBlank's grid when it is held on the display's vsync
    // (the limit's whole vsyncs, or the steady option's step), else the limit's when it divides the refresh rate (else 1:
    // as soon as ready, one a vsync at most)
    const double refresh = 1e9 / static_cast<double>(period);
    int n = 1;
    g_frac_step = 0;  // (fractional cadence off unless this present's cap asks for it)
    const int game_n = mh4n::pacing::g_frame_vblanks.load(std::memory_order_relaxed);
    const uint64_t vblank = mh4n::pacing::g_vblank_period_ns.load(std::memory_order_relaxed);
    bool paced = false;
    if (game_n > 0 && vblank > 0 && mh4n::pacing::g_vblank_lock_ns.load(std::memory_order_relaxed) >= 0) {
        // The game's frame in the display's periods: its VBlanks at the VBlank's own period. That is the display's when
        // gsp FollowDisplay holds the VBlank on it; when the system runs this app's display at another rate (a 30 FPS
        // vote given a 30 Hz frame-rate override on a 120 Hz panel, or a panel kept at 90 or 120 Hz) the VBlank keeps its
        // own 60 Hz clock, and a 30 cap's 2 VBlanks a frame are 1 period of 33.3 ms (4 of 8.3 ms). Taken as vsyncs they
        // spaced the buffers 66.7 ms apart: 15 FPS at most, 10 to 12 with a late frame (4u-native #21). A frame that is
        // no whole number of periods (60 FPS on 90 Hz) is not paced.
        // (MH4U_PACE_VBLANKS=1: the VBlanks taken as vsyncs, as before; an A/B aid)
        static const bool as_before = [] {
            const char* v = std::getenv("MH4U_PACE_VBLANKS");
            return v != nullptr && *v == '1';
        }();
        const double periods = game_n * static_cast<double>(vblank) / static_cast<double>(period);
        const long k = std::lround(periods);
        if (as_before) {
            n = game_n;
            paced = true;
        } else if (k >= 1 && std::fabs(periods - static_cast<double>(k)) <= 0.03 * static_cast<double>(k)) {
            n = static_cast<int>(k);
            paced = true;
        }
        // (1.2.7) else the fall-through below: a game whose VBlank count makes no whole number of the display's
        // periods - the X6882's log: the panel voted 120 Hz for frame generation, the game held on its VBlank, and
        // its frames took 1 and 2 VBlanks in turn, so `periods` sat at ~1.5 and this branch left the buffers
        // unpaced - while the cap's own cadence (60 of 120: 2 vsyncs a frame) knew better. Worse, the frame
        // generator reads the cadence (n >= 2) to decide whether to make pictures at all: unpaced, it never made
        // one on that phone (the log's "not making pictures ... not at half the refresh rate or less", 0 of 2950),
        // and the drops of a GPU-bound game read as raw judder on the 120 Hz panel. The cap's cadence it is.
    }
    if (!paced && fps_cap > 0 && fps_cap < refresh * 0.98) {
        // (MH4U_FRAC_PACE=0: the fractional cadence off) A cap that is no whole fraction of the refresh (50 FPS on a
        // 120 Hz panel: 2.4 vsyncs a frame) kept the buffers unpaced before, their spread read as judder. The slots now
        // keep the average: n vsyncs and then n + 1, the part of a vsync carried over the frames (a 3:2 cadence at 50
        // on 120). The n >= 2 check below lets a fractional 1.4 through: 1 and then 2 vsyncs.
        static const bool frac_pace = [] {
            const char* v = std::getenv("MH4U_FRAC_PACE");
            return !(v != nullptr && std::strcmp(v, "0") == 0);
        }();
        const double exact = refresh / static_cast<double>(fps_cap);
        const int k = std::max(1, static_cast<int>(std::lround(exact)));
        if (std::fabs(refresh / k - fps_cap) <= 0.02 * fps_cap) {
            n = k;
        } else if (exact >= 1.15 && frac_pace) {
            n = static_cast<int>(exact);
            g_frac_step = exact - static_cast<double>(n);
        }
    }
    // (1.1.1, the G100's judder at 28 to 42 of a 60 cap, log.txt's own lines) the branches above chose a cadence
    // from the cap and the VBlank - but the game cannot hold it: at n = 1 the buffers were left unpaced, at n >= 2
    // they chased it, and either way showed for uneven vsyncs (16 and 25 ms in turn: the lag that reads as stutter
    // though the fps counter is near the limit). The frames' own measured rate paces them instead - a whole n when
    // it divides the refresh, else the fractional cadence of n and n + 1 (a 3:2 at 40 on 60 Hz) - and it gives way
    // to the cap's own cadence whenever the game holds it again
    // (1.1.2) the measured cadence held once found: the EMA (only inliers move it now) crosses a cadence boundary
    // once in a while on its way between two rates, and the buffers paced a frame to the old cadence, a frame to the
    // new one, every few seconds - the G99's log again. The measured rate must move 5 % off the cadence it is held
    // at (a heavier scene, not the EMA's drift) before the cadence is chosen again, and its first choice stands.
    static int64_t held_measured_ms = 0;  // (the measured rate the held cadence came from, 0: none held)
    if (g_pacer.ema_ns > 0) {
        const double measured = 1e9 / static_cast<double>(g_pacer.ema_ns);
        const bool moved = held_measured_ms == 0 ||
                           std::fabs(1e9 / static_cast<double>(held_measured_ms) - measured) > 0.05 * measured;
        // (1.2.6) the gate lowered to a QUARTER under the refresh: a rate just short of it (45 to 58 of a 60 cap -
        // "our build lags below 50 fps" while "the khrone build is smooth even while frame drops") is a game with
        // frame drops, not a game that cannot hold its cap, and the cadence's fixed slots only spread those drops
        // over more vsyncs: every buffer held for its slot's whole time, the uneven arrival of the frames read as
        // judder ON TOP of the drops, twice the lag of the khorne build's "shown when ready". The old gate
        // (measured < refresh * 0.92) took such a rate as a cadence of 1 with a fractional step (1 and 2 vsyncs in
        // turn) at the display's own margin - the worst of both. A game a quarter under its cap keeps each picture
        // shown when ready: the drops stay as short as the frames that made them, and the input reads the sooner.
        // (a whole n still takes it when the rate really is a whole fraction: 30 of 60, 20 of 60, 40 of 120)
        // (1.2.7) WHOLE FRACTIONS ONLY now: the fractional cadence it chose before (a measured 45 to 54 of a 60
        // cap on a 120 Hz panel: 2 and 3 vsyncs in turn) replaced the cap's own steady 2 with an alternation the
        // frame generator's pictures then chased - and the X6882's log shows why the alternation is wrong for a
        // game under its cap anyway: the frames arrive unevenly, and a fixed 2:3 that holds each buffer for its
        // slot's whole time adds hold to hold. A measured rate that makes no whole fraction of the refresh now
        // leaves the branches above alone: the cap's cadence when it chose one (frame generation keeps its steady
        // grid), "shown when ready" when none did - the drops stay as short as the frames that made them.
        if (moved && measured >= 20.0 && measured < refresh * 0.75 &&
            (n == 1 || (fps_cap > 0 && measured < fps_cap * 0.9))) {
            const double exact = refresh / measured;
            const int k = std::max(1, static_cast<int>(std::lround(exact)));
            if (std::fabs(refresh / k - measured) <= 0.02 * measured) {
                n = k;
                g_frac_step = 0.0;
            } else if (n == 1) {
                // (a rate with no cadence to give: only when the branches above left the buffers unpaced - a
                // cadence already in force is never un-paced by a measurement that cannot better it)
                g_frac_step = 0.0;
            }
            held_measured_ms = g_pacer.ema_ns / 1000000;
        }
    }
    {  // (log.txt: how the buffers are timed, when that changes; at most a line every 5 s and 40 in all)
        static int told_n = -1, lines = 0;
        static int64_t told_period = 0, told_at = 0;
        if ((n != told_n || std::llabs(period - told_period) > period / 20) && now - told_at > 5000000000LL && lines < 40) {
            told_n = n, told_period = period, told_at = now, ++lines;
            std::fprintf(stderr, "[perf] the display's vsync every %.2f ms (presentation margin %.1f ms): %s\n",
                         static_cast<double>(period) / 1e6, static_cast<double>(margin) / 1e6,
                         g_frac_step > 0.0
                             ? (std::to_string(n) + " and " + std::to_string(n + 1) + " vsyncs a game frame").c_str()
                             : n >= 2 ? (std::to_string(n) + " vsyncs a game frame").c_str()
                                      : "each picture shown when ready");
        }
    }
    g_told_n.store(n, std::memory_order_relaxed);
    if (n < 2 && g_frac_step <= 0.0) {
        // At the refresh rate (or a limit that does not divide it) there is no cadence to keep: each buffer is shown when
        // ready. Given times there, a GPU-bound Anbernic at 49 FPS of 60 had 6 % of its buffers dropped (two taken in one
        // vsync) and more frames shown twice.
        g_pacer = Pacer{};
        return;
    }
    g_active = true;
    g_cadence = n;
    static const bool phase_on = [] {
        const char* v = std::getenv("MH4U_PHASE");
        return !(v != nullptr && std::strcmp(v, "0") == 0);
    }();
    // the first vsync of the grid at or after now + margin
    const int64_t t = now + margin;
    const int64_t earliest = vsync + ((t - vsync + period - 1) / period) * period;
    Pacer& p = g_pacer;
    if (p.last_slot != 0 && p.last_slot < now - 4 * period * n) {
        p = Pacer{};  // (nothing presented for a while: a new start)
    }
    int64_t slot = std::max(earliest, p.last_slot);
    if (follow > 0 && new_frame && p.last_slot != 0) {  // (frame generation: the game's picture after the made one)
        slot = std::max(slot, p.last_slot + follow * period);
        new_frame = false;  // (the cadence, and the phase, stay the made picture's)
    }
    bool late = false;    // (this frame came too late for the cadence's slot)
    int64_t jump = 0;     // (how much later than that slot it is shown: the slots' move)
    if (new_frame) {
        // (after a hitch, a frame more than a period late, the next frame starts the cadence again, a vsync after the
        // hitch's at the least: the hitch already broke it, and kept the slots would stay late by the hitch's whole jump
        // until the phase took it back, 30 to 50 s after a load)
        int64_t step = n;
        if (g_frac_step > 0.0) {  // (fractional cadence: the odd vsync of the average, kept round)
            p.frac += g_frac_step;
            if (p.frac >= 1.0) {
                p.frac -= 1.0;
                step += 1;
            }
            if (p.anew) p.frac = 0;  // (the cadence starts again: the carried part starts at 0 too, not mid-cycle)
        }
        const int64_t want = p.last_frame_slot + (p.anew ? period : step * period);
        late = p.last_frame_slot != 0 && want < earliest;
        if (late) jump = earliest - want;
        p.anew = late && jump > period;
        if (p.last_frame_slot == 0 || want < earliest) {
            if (p.moved_at != 0 && now - p.moved_at < 10000000000LL) {
                p.window = std::min<int64_t>(p.window * 2, 32000000000LL);  // (moved earlier too soon)
            }
            p.moved_at = 0;
            p.run_since = 0;
        } else {
            slot = std::max(slot, want);
            if (want - earliest >= period && !phase_on) {
                if (p.run_since == 0) p.run_since = now;
                if (now - p.run_since >= p.window && slot == want) {
                    slot -= period;  // (still not before `earliest`: a whole period early)
                    p.moved_at = now;
                    p.run_since = 0;
                }
            } else {
                p.run_since = 0;
            }
            slot = std::max(slot, p.last_slot);
        }
        p.last_frame_slot = slot;
        // The phase (MH4U_PHASE=0: off). The slots keep the cadence and only ever move later, by a period, for a frame
        // that came too late for its slot; the time a frame's slot leaves to spare (its slack) is latency the player
        // feels. When every one of the last 600 frames (300 at least: 10 to 20 s at 30 FPS) had more than 2.5 ms of
        // slack, and 150 frames went by since the last move or the last frame that missed its slot (60 when the slack is
        // over a period), the game's VBlank moves later by the smallest slack less 2 ms (at most a quarter of a
        // period, three eighths of one when the slack is over a period; half of it settled 8 ms later on the Anbernic at
        // 30 FPS, 39 ms from the present to the slot against 31): its frames read the
        // controls later and reach the same slots (gsp FollowDisplay takes the VBlank there over a few VBlanks). It never
        // moves earlier: a frame that misses its slot moves the slots a period later instead (shown a vsync late once).
        // The slack kept is the smallest of 10 to 20 s, so a frame that takes longer than any of those misses its slot:
        // with the smallest of the last 2 to 5 s, a Moto g06 and the Anbernic at 30 FPS had 8 frames a minute shown a
        // vsync late. Without the phase the slots moved a period earlier only after 2 to 32 s with every frame a whole
        // period early, a short interval each time, and a Moto g06 at 30 FPS kept its slots six or seven vsyncs after
        // its frames' start where four or five sufficed.
        if (phase_on && mh4n::pacing::g_vblank_lock_ns.load(std::memory_order_relaxed) >= 0) {
            Phase& ph = g_phase;
            if (ph.base < 0) ph.base = mh4n::pacing::g_vblank_lock_ns.load(std::memory_order_relaxed);
            // A frame more than a period too late (a load's or a texture's hitch, not the frames' usual spread) is not
            // kept: the cadence starts again after it (anew), so the frames after it have the slack they had before.
            if (!(late && jump > period)) {
                ph.slack[ph.count % 600] = slot - (now + margin);
                ++ph.count;
                ph.since = late ? 0 : ph.since + 1;
            }
            const int k = std::min(ph.count, 600);
            const int64_t low = ph.count >= 300 ? *std::min_element(ph.slack, ph.slack + k) : 0;
            if (low > 2500000 && ph.since >= (low > period ? 60 : 150)) {
                // (under half a period a move: FollowDisplay takes the VBlank to the nearer of the two ways round)
                const int64_t step = std::min(low - 2000000, low > period ? period * 3 / 8 : period / 4);
                ph.shift = (ph.shift + step) % period;
                mh4n::pacing::g_vblank_lock_ns.store((ph.base + ph.shift) % period, std::memory_order_relaxed);
                mh4n::pacing::Mark(mh4n::pacing::kAppPhase, static_cast<std::uint32_t>(ph.shift / 1000));
                for (int i = 0; i < k; ++i) ph.slack[i] -= step;
                ph.since = 0;
            }
        }
    }
    p.last_slot = slot;
    if (sent != nullptr) sent->slot = slot;
    set_time(display, surface, static_cast<EGLnsecsANDROID>(slot - period / 2));
    mh4n::pacing::Mark(mh4n::pacing::kAppPresentSlot, static_cast<std::uint32_t>(std::max<int64_t>(0, slot - now) / 1000));
}
