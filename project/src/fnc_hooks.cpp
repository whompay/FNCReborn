// Game-specific function overrides for Fight Night Champion (default.xex v0.0.0.3,
// media 2DC50868). Addresses are only valid for that executable.
//
// Recompiled functions are weak symbols; defining one here replaces it, and
// __imp__<name> is always the original.

#include <atomic>
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc.h>

REXCVAR_DEFINE_DOUBLE(fnc_frame_rate, 60.0, "Game",
                      "Frame rate cap. The retail game runs at 30. Set 30 to restore it.");
REXCVAR_DEFINE_BOOL(fnc_nan_repair, true, "Game",
                    "Replace newly created NaNs with 0. Without it the boxers and the ring are "
                    "missing in the last Champion Mode fight.");
REXCVAR_DEFINE_INT32(fnc_sim_timer_mode, 2, "Game",
                     "Fight timer: 2 = real time (correct speed below 60 fps), -1 = original "
                     "(fights run in slow motion below 60 fps)");
REXCVAR_DEFINE_DOUBLE(fnc_sim_timer_cap, 4.0, "Game",
                      "Largest fight time step in real time mode, in 1/60 s steps (the game uses 3); "
                      "below 60/cap fps fights slow down again");
REXCVAR_DEFINE_INT32(fnc_champion_start, 0, "Game",
                     "For testing: story step a new Champion Mode game starts at (0 = the beginning, "
                     "48 = the last fight)");
REXCVAR_DEFINE_BOOL(fnc_one_punch_ko, false, "Game",
                    "For testing: every punch you land on the opponent is a one-punch knockout");

// ---------------------------------------------------------------------------
// 60 FPS.
// sub_827C6380 builds one of the game's fixed-rate frame timers; f1 = rate in Hz,
// which sub_827C5E60 turns into a tick period (timebase / rate). The game makes
// exactly two, each once:
//   sub_822A9570 -> 30 Hz (constant 0x82008430), returns to 0x822A9594  <- changed
//   sub_822AA558 -> 60 Hz (constant 0x82008454), returns to 0x822AA580  <- rate untouched,
//                   mode/cap changed (see "Fight speed" below)
// The community "Unlock FPS" patch for TU2 (illusion, xenia-canary/game-patches)
// raises the same 30.0 constant (it sits at 0x82008574 in TU2).
// ---------------------------------------------------------------------------
// Guest address -> host pointer (the 0xE0000000+ range is offset by 4 KB).
static uint8_t* GuestPtr(uint8_t* base, uint32_t a) {
  return base + a + (a >= 0xE0000000u ? 0x1000u : 0u);
}

extern "C" void __imp__sub_827C6380(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_827C6380(PPCContext& __restrict ctx, uint8_t* base) {
  bool fight_timer = ctx.lr == 0x822AA580 && ctx.f1.f64 == 60.0;
  if (fight_timer) {
    int32_t mode = REXCVAR_GET(fnc_sim_timer_mode);
    if (mode == 1 || mode == 2) {
      REXLOG_INFO("[FNC-SPEED] fight timer mode {} -> {} (fnc_sim_timer_mode)", ctx.r5.u32, mode);
      ctx.r5.u64 = uint64_t(mode);
    }
  }
  if (ctx.lr == 0x822A9594 && ctx.f1.f64 == 30.0) {
    // Runs once, at startup: also the place to apply fnc_nan_repair, which the
    // recompiled code reads (rex/ppc/nan_repair.h in the SDK patch).
    rex::ppc::nan_repair = REXCVAR_GET(fnc_nan_repair);
    REXLOG_INFO("[FNC-NAN] repair {}", REXCVAR_GET(fnc_nan_repair) ? "on" : "off");
    double rate = REXCVAR_GET(fnc_frame_rate);
    if (rate >= 10.0 && rate <= 240.0 && rate != 30.0) {
      REXLOG_INFO("[FNC-60FPS] frame timer 30 Hz -> {:.0f} Hz (fnc_frame_rate)", rate);
      ctx.f1.f64 = rate;
    } else {
      REXLOG_INFO("[FNC-60FPS] frame timer left at 30 Hz (fnc_frame_rate = {})", rate);
    }
  }
  uint32_t timer = ctx.r3.u32;
  __imp__sub_827C6380(ctx, base);
  int32_t mode = REXCVAR_GET(fnc_sim_timer_mode);
  double cap = REXCVAR_GET(fnc_sim_timer_cap);
  if (fight_timer && (mode == 1 || mode == 2) && cap >= 1.0 && cap <= 10.0 && cap != 3.0) {
    // +72 period, +88 largest step (3 periods), both 64-bit timer ticks.
    uint8_t* p = GuestPtr(base, timer);
    uint64_t period = __builtin_bswap64(*reinterpret_cast<uint64_t*>(p + 72));
    *reinterpret_cast<uint64_t*>(p + 88) = __builtin_bswap64(uint64_t(double(period) * cap));
  }
}

// ---------------------------------------------------------------------------
// Fight speed below 60 fps.
// The timer object built by sub_827C6380 has a mode (+56): 0 = every update is
// one fixed period, 1 = the real time since the last update, 2 = real time
// capped at +88 (3 periods). The 30 Hz frame timer uses mode 1, but the 60 Hz
// fight timer (sub_822AA558) uses mode 0, so below 60 fps fights ran in slow
// motion (about 1/3 speed at 20 fps). fnc_sim_timer_mode switches it to mode 2.
//
// That alone is not enough: the fight timer's update (sub_822AA690, this =
// timer + 176) stores the step of its first call (+32, flag +36) and writes
// that stored step times the time scale (+28) back to the timer's step (+132,
// this - 44) on every call, and the fight code uses that value. Clearing the
// flag before each call makes it store the current step instead.
// ---------------------------------------------------------------------------

// Fight time advanced so far, in microseconds (fight speed in the F1 counter).
std::atomic<uint64_t> g_fnc_fight_time_us{0};

extern "C" void __imp__sub_822AA690(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_822AA690(PPCContext& __restrict ctx, uint8_t* base) {
  uint32_t self = ctx.r3.u32;  // the original reuses r3 for its tail call
  int32_t mode = REXCVAR_GET(fnc_sim_timer_mode);
  if (mode == 1 || mode == 2) {
    *GuestPtr(base, self + 36) = 0;
  }
  __imp__sub_822AA690(ctx, base);
  uint32_t bits = __builtin_bswap32(*reinterpret_cast<uint32_t*>(GuestPtr(base, self - 44)));
  float step;
  std::memcpy(&step, &bits, sizeof(step));
  if (step > 0.0f && step < 1.0f) {
    g_fnc_fight_time_us.fetch_add(uint64_t(double(step) * 1e6), std::memory_order_relaxed);
  }
}

// ---------------------------------------------------------------------------
// Testing aid: start a new Champion Mode story at a later step.
// The story is a list of 52 steps (movie_mode collection b7031049 in
// attribdb.vlt): even steps are fights and training, odd steps are saves.
// Step 48 is fight_22, the last fight. sub_82D01978 sets the current step;
// StartNewMovieMode (sub_82DAB4A0) calls it with 0, returning to 0x82DAB4D4.
// ---------------------------------------------------------------------------
extern "C" void __imp__sub_82D01978(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_82D01978(PPCContext& __restrict ctx, uint8_t* base) {
  int32_t start = REXCVAR_GET(fnc_champion_start);
  if (ctx.lr == 0x82DAB4D4 && ctx.r4.u32 == 0 && start > 0 && start < 52) {
    REXLOG_INFO("[FNC-CHAMP] new story starts at step {} (fnc_champion_start)", start);
    ctx.r4.u64 = uint64_t(start);
  }
  __imp__sub_82D01978(ctx, base);
}

// ---------------------------------------------------------------------------
// Testing: one-punch knockouts (fnc_one_punch_ko).
// sub_823BD918(r3 = boxer that was hit, f1 = damage, r5 = punch) is the game's own
// roll for a special hit. On a hit it returns 1 and sets health (+16) to 0 and the
// kind (+72), where 3 comes from the rarest roll and is taken to be the one-punch
// KO. +12 is the boxer's index; 0 is the player, 1 the opponent.
// The knockdown itself (sub_823B6EB0) also needs the flags +298 and +299, which the
// last Champion Mode fight keeps off for the opponent early on, and +295 (damage on).
// The caller uses only the low byte of r3 and keeps its own copy of the damage.
// ---------------------------------------------------------------------------
static uint32_t LoadU32(uint8_t* base, uint32_t addr) {
  uint32_t v;
  std::memcpy(&v, GuestPtr(base, addr), 4);
  return __builtin_bswap32(v);
}
static void StoreU32(uint8_t* base, uint32_t addr, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(GuestPtr(base, addr), &v, 4);
}

extern "C" void __imp__sub_823BD918(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_823BD918(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t boxer = ctx.r3.u32;
  const double damage = ctx.f1.f64;
  __imp__sub_823BD918(ctx, base);
  if (!REXCVAR_GET(fnc_one_punch_ko)) return;
  const uint32_t index = LoadU32(base, boxer + 12);
  REXLOG_INFO("[FNC-KO] boxer {} hit: damage {:.4f}, health {:08X}, flags {}{}{}{}{}, game said {}",
              index, damage, LoadU32(base, boxer + 16), *GuestPtr(base, boxer + 295),
              *GuestPtr(base, boxer + 296), *GuestPtr(base, boxer + 297),
              *GuestPtr(base, boxer + 298), *GuestPtr(base, boxer + 299), ctx.r3.u32 & 0xFF);
  if (damage <= 0.0 || index != 1) return;
  StoreU32(base, boxer + 16, 0);  // health 0.0f
  StoreU32(base, boxer + 72, 3);
  // The scenario's protection: damage (+295), knockdowns (+298, +299) and the rest.
  for (uint32_t flag = 293; flag <= 299; ++flag) *GuestPtr(base, boxer + flag) = 1;
  ctx.r3.u64 = 1;
}

// sub_823B6EB0(r3 = boxer): drops the boxer if health is low enough and the flags
// allow it; returns 1 when it does.
extern "C" void __imp__sub_823B6EB0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_823B6EB0(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t boxer = ctx.r3.u32;
  __imp__sub_823B6EB0(ctx, base);
  if (!REXCVAR_GET(fnc_one_punch_ko) || !(ctx.r3.u32 & 0xFF)) return;
  REXLOG_INFO("[FNC-KO] boxer {} goes down", LoadU32(base, boxer + 12));
}
