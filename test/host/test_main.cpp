#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <vector>
#include "color.h"
#include "palette.h"
#include "validate.h"
#include "anim.h"
#include "config.h"

// --- Honest stubs for Video/Calibrate host contracts (no config.cpp on host) ---
TreeRound rounds[256] = {{10, 3, 2}};
uint16_t rounds_count = 1;
void LoadCalibration()
{
  rounds_count = 1;
  rounds[0].r_width = 10;
  rounds[0].r_azimuth = 3;
  rounds[0].r_ypos = 2;
}

static bool eq(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void testColor()
{
  assert(eq(Color(), Color(0, 0, 0)));
  assert(eq(Color(0x112233), Color(0x11, 0x22, 0x33)));

  // fade: subtract with saturation at 0
  Color c(10, 5, 0);
  c.fade(5);
  assert(eq(c, Color(5, 0, 0)));
  c.fade(0);
  assert(eq(c, Color(5, 0, 0)));
  c.fade(255);
  assert(eq(c, Color(0, 0, 0)));

  // brightness: scale, edges
  assert(eq(Color(255, 128, 0).brightness(0), Color(0, 0, 0)));
  assert(eq(Color(255, 128, 0).brightness(255), Color(255, 128, 0)));
  assert(eq(Color(255, 128, 0).brightness(128), Color(128, 64, 0)));

  // interpolate: edges and middle
  Color black(0, 0, 0), white(255, 255, 255);
  assert(eq(black.interpolate(white, 0), black));
  assert(eq(black.interpolate(white, 255), white));
  assert(eq(black.interpolate(white, 128), Color(128, 128, 128)));
  assert(eq(white.interpolate(black, 255), black));

  // gamma: monotonic, gamma(0)=0, gamma(255)=255 for all 256
  int prev = -1;
  for (int v = 0; v < 256; v++)
  {
    Color g((uint8_t)v, (uint8_t)v, (uint8_t)v);
    g.gammaCorrection();
    assert(g.r == g.g && g.g == g.b);
    assert((int)g.r >= prev);
    prev = g.r;
    if (v == 0) assert(g.r == 0);
    if (v == 255) assert(g.r == 255);
  }
}

static void testPalettes()
{
  Palette *pals[] = {&PalRgb, &PalRainbow, &PalRainbowStripe, &PalParty,
                     &PalHeat, &PalFire, &PalIceBlue};
  for (Palette *p : pals)
  {
    assert(p->numColors > 0);
    assert(p->colors != nullptr);
    for (int i = 0; i < 256; i++)
      (void)p->getPalColor((uint8_t)i); // must not crash (ASan/UBSan)
  }

  // B16: empty palette -> black
  Palette empty{0, nullptr};
  for (int v : {0, 1, 128, 255})
    assert(eq(empty.getPalColor((uint8_t)v), Color(0)));
  Palette neg{-1, nullptr};
  assert(eq(neg.getPalColor(128), Color(0)));

  // one-color palette -> that color everywhere
  Color one[] = {Color(0x112233)};
  Palette single{1, one};
  for (int i = 0; i < 256; i++)
    assert(eq(single.getPalColor((uint8_t)i), Color(0x112233)));
}

static void testValidate()
{
  // B1 udpPacketOk
  assert(udpPacketOk(0, 1344));
  assert(udpPacketOk(1344, 1344));
  assert(!udpPacketOk(1345, 1344));
  assert(!udpPacketOk(1, 0));

  // B3 clampPaletteIndex / B19 resolvePaletteIndex
  assert(clampPaletteIndex(0, 8) == 0);
  assert(clampPaletteIndex(3, 8) == 3);
  assert(clampPaletteIndex(7, 8) == 7);
  assert(clampPaletteIndex(-1, 8) == 0);
  assert(clampPaletteIndex(8, 8) == 0);
  assert(clampPaletteIndex(999, 8) == 0);
  assert(clampPaletteIndex(3, 0) == 0);
  assert(resolvePaletteIndex(101, 8, 7) == 7);
  assert(resolvePaletteIndex(999999, 8, 7) == 7);
  assert(resolvePaletteIndex(7, 8, 7) == 7);
  assert(resolvePaletteIndex(100, 8, 7) == 0);
  assert(resolvePaletteIndex(-5, 8, 7) == 0);

  // clampAnimId
  const int known[] = {0, 1, 2, 12, 98, 99, 100, 101};
  assert(clampAnimId(0, known, 8, 101) == 0);
  assert(clampAnimId(98, known, 8, 101) == 98);
  assert(clampAnimId(42, known, 8, 101) == 101);
  assert(clampAnimId(-1, known, 8, 101) == 101);
  assert(clampAnimId(1, nullptr, 0, 101) == 101);

  // B5 clampRoundsCount
  assert(clampRoundsCount(0) == 0);
  assert(clampRoundsCount(10) == 10);
  assert(clampRoundsCount(256) == 256);
  assert(clampRoundsCount(257) == 256);
  assert(clampRoundsCount(10000) == 256);

  // B6 parseWsColor
  Color out(1, 2, 3);
  const uint8_t good[] = "CFF0080";
  assert(parseWsColor(good, 7, out));
  assert(eq(out, Color(255, 0, 128)));
  assert(parseWsColor((const uint8_t *)"Cff0080", 7, out));
  assert(eq(out, Color(255, 0, 128)));
  assert(parseWsColor((const uint8_t *)"CFF0080extra", 12, out));

  Color sentinel(9, 9, 9);
  assert(!parseWsColor(good, 6, sentinel));
  assert(!parseWsColor((const uint8_t *)"XFF0080", 7, sentinel));
  assert(!parseWsColor((const uint8_t *)"CGG0080", 7, sentinel));
  assert(!parseWsColor((const uint8_t *)"CFF00 0", 7, sentinel));
  assert(!parseWsColor(nullptr, 7, sentinel));
  assert(eq(sentinel, Color(9, 9, 9))); // untouched on failure

  // B8 validRow
  assert(validRow(0, 28));
  assert(validRow(27, 28));
  assert(!validRow(28, 28));
  assert(!validRow(-1, 28));
  assert(!validRow(0, 0));

  // B2 hasCapacity (M4)
  assert(hasCapacity(0, 1312));
  assert(hasCapacity(1311, 1312));
  assert(!hasCapacity(1312, 1312));
  assert(!hasCapacity(99999, 1312));
  assert(!hasCapacity(0, 0));

  // B7 clampPaletteCut (M4)
  assert(clampPaletteCut(1) == 1);
  assert(clampPaletteCut(4) == 4);
  assert(clampPaletteCut(0) == 1);
  assert(clampPaletteCut(-3) == 1);

  // B4 clampCustomColorCount (M4)
  assert(clampCustomColorCount(0, 64) == 0);
  assert(clampCustomColorCount(10, 64) == 10);
  assert(clampCustomColorCount(64, 64) == 64);
  assert(clampCustomColorCount(65, 64) == 64);
  assert(clampCustomColorCount(10000, 64) == 64);
  assert(clampCustomColorCount(-5, 64) == 0);
  assert(clampCustomColorCount(5, 0) == 0);
  assert(clampCustomColorCount(5, -1) == 0);
}

// ---- E2: Rng, registry/factory, effect contracts (GARL-4) ----

struct Sim
{
  Color leds[LEDS_ALL];
  Color ledstmp[LEDS_ALL];
  uint8_t seq[LEDS_ALL];
  uint16_t positions[LEDS_ALL];
  VideoFrame video;
  Rng rng{42};
  bool powerOff = false;
  Context ctx;
  EffectInstance *inst = nullptr;
};

static const int kAllIds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 98, 99, 100, 101};

static void simInit(Sim &s, int id, Palette *pal, uint32_t seed, int n = LEDS_ALL)
{
  memset(s.leds, 0, sizeof(s.leds));
  memset(s.ledstmp, 0, sizeof(s.ledstmp));
  memset(s.seq, 0, sizeof(s.seq));
  memset(s.positions, 0, sizeof(s.positions));
  s.video.clear();
  // Non-black video pattern so the Video effect has something to show.
  for (int x = 0; x < VIDEO_WIDTH; x++)
    for (int y = 0; y < VIDEO_HEIGHT; y++)
      s.video.set(x, y, Color((uint8_t)(10 + x * 13), (uint8_t)(20 + y * 7), (uint8_t)(30 + x + y)));
  s.rng = Rng(seed);
  s.powerOff = false;
  s.inst = createEffect(id);
  s.ctx = Context();
  s.ctx.n = n;
  s.ctx.leds = s.leds;
  s.ctx.palette = pal;
  s.ctx.rng = &s.rng;
  s.ctx.video = &s.video;
  s.ctx.scratch.seq = s.seq;
  s.ctx.scratch.positions = s.positions;
  s.ctx.scratch.ledstmp = s.ledstmp;
  s.ctx.powerOff = &s.powerOff;
  s.ctx.speed = s.inst->params.speed;
  s.inst->def->setup(*s.inst, s.ctx);
}

static void simRunSeconds(Sim &s, float seconds, float dt)
{
  s.ctx.dtSec = dt;
  int steps = (int)(seconds / dt + 0.5f);
  for (int i = 0; i < steps; i++)
  {
    s.ctx.nowSec += dt;
    s.inst->def->run(*s.inst, s.ctx);
  }
}

static bool frameAllBlack(const Color *leds, int n)
{
  for (int i = 0; i < n; i++)
    if (leds[i].r || leds[i].g || leds[i].b)
      return false;
  return true;
}

static void testRng()
{
  Rng a(42), b(42), c(43);
  for (int i = 0; i < 100; i++)
    assert(a.next() == b.next());
  assert(Rng(42).next() != c.next());
  // Arduino semantics [min,max)
  Rng r(7);
  for (int i = 0; i < 1000; i++)
  {
    int v = r.nextInt(3, 8);
    assert(v >= 3 && v < 8);
    int w = r.nextInt(5);
    assert(w >= 0 && w < 5);
    float f = r.nextFloat01();
    assert(f >= 0.0f && f < 1.0f);
  }
  assert(Rng(1).nextInt(5, 5) == 5);
  assert(Rng(1).nextInt(5, 2) == 5);
}

static void testRegistry()
{
  for (int id : kAllIds)
  {
    const EffectDef *def = findEffect(id);
    assert(def != nullptr && def->id == id && def->setup && def->run);
  }
  // Unknown -> Off
  assert(findEffect(9999) == offEffectDef());
  assert(findEffect(-1) == offEffectDef());
  assert(findEffect(55) == offEffectDef());
  assert(offEffectDef()->id == 101);
  assert(effectCount() == (int)(sizeof(kAllIds) / sizeof(kAllIds[0])));

  // Factory resets state; a second create with the same params is clean.
  EffectParams params;
  params.speed = 2.0f;
  EffectInstance *one = createEffect(1, params);
  assert(one->def == findEffect(1) && one->params.speed == 2.0f);
  one->st.posF = 123.0f;
  one->st.inc = -7;
  EffectInstance *two = createEffect(1, params);
  assert(two == one); // single active instance pool
  assert(two->st.posF == 0.0f && two->st.inc == 0);
  assert(createEffect(424242)->def == offEffectDef());
}

static void testEffectContracts()
{
  auto sim = std::make_unique<Sim>();
  Palette empty{0, nullptr};
  Palette *pals[] = {&PalRainbow, &empty};
  for (int id : kAllIds)
  {
    for (Palette *pal : pals)
    {
      std::vector<Color> first, second;
      for (int attempt = 0; attempt < 2; attempt++)
      {
        simInit(*sim, id, pal, 42);
        const EffectDef *def = sim->inst->def;
        float dt = def->periodMs > 0 ? (float)def->periodMs / 1000.0f : 0.02f;
        simRunSeconds(*sim, 3.0f, dt); // ASan: must not crash
        std::vector<Color> frame(sim->leds, sim->leds + LEDS_ALL);
        if (attempt == 0)
          first = frame;
        else
          second = frame;
      }
      // Deterministic: same seed -> bit-identical frame.
      assert(first.size() == second.size());
      assert(memcmp(first.data(), second.data(), first.size() * sizeof(Color)) == 0);
      // Builtin palette: not all black, except Off (101).
      if (pal == &PalRainbow && id != 101)
        assert(!frameAllBlack(first.data(), LEDS_ALL));
    }
  }
}

static void testPeriodIndependence()
{
  auto sim = std::make_unique<Sim>();
  float posA = 0, posB = 0;
  // PixieDust: 2 s at dt=0.01 vs dt=0.04 -> posF within 1 px.
  simInit(*sim, 1, &PalRainbow, 42);
  simRunSeconds(*sim, 2.0f, 0.01f);
  posA = sim->inst->st.posF;
  float dirA = (float)sim->inst->st.inc;
  simInit(*sim, 1, &PalRainbow, 42);
  simRunSeconds(*sim, 2.0f, 0.04f);
  posB = sim->inst->st.posF;
  assert((dirA > 0) == (sim->inst->st.inc > 0)); // same seed, same direction
  float diff = posA > posB ? posA - posB : posB - posA;
  assert(diff < 1.0f);
}

static void testInvariants()
{
  auto sim = std::make_unique<Sim>();

  // Off is black.
  simInit(*sim, 101, &PalRainbow, 42);
  simRunSeconds(*sim, 0.5f, 0.02f);
  assert(frameAllBlack(sim->leds, LEDS_ALL));

  // Fill = palette[0].
  simInit(*sim, ANIM_FILL_ID, &PalRainbow, 42);
  simRunSeconds(*sim, 0.1f, 0.02f);
  Color expect = PalRainbow.getPalColor(0);
  for (int i = 0; i < LEDS_ALL; i++)
    assert(eq(sim->leds[i], expect));

  // Sparkr positions are a permutation after setup.
  simInit(*sim, 3, &PalRainbow, 42);
  {
    std::vector<bool> seen(LEDS_ALL, false);
    for (int i = 0; i < LEDS_ALL; i++)
    {
      assert(sim->positions[i] < LEDS_ALL);
      assert(!seen[sim->positions[i]]);
      seen[sim->positions[i]] = true;
    }
  }

  // Spread has non-black pixels after spawns.
  simInit(*sim, 8, &PalRainbow, 42);
  simRunSeconds(*sim, 2.0f, 0.02f);
  assert(!frameAllBlack(sim->leds, LEDS_ALL));

  // PixieDust posF is monotonic in its direction (3 s: no wrap reset yet).
  simInit(*sim, 1, &PalRainbow, 42);
  {
    sim->ctx.dtSec = 0.02f;
    float prev = sim->inst->st.posF;
    bool forward = sim->inst->st.inc > 0;
    for (int i = 0; i < 150; i++)
    {
      sim->ctx.nowSec += 0.02f;
      sim->inst->def->run(*sim->inst, sim->ctx);
      float cur = sim->inst->st.posF;
      assert(forward ? (cur >= prev) : (cur <= prev));
      prev = cur;
    }
  }

  // PixieDust sweep is N-independent and pinned: in sweepSec=6 s the boundary
  // travels exactly one strip length at any N (reviewer addition, GARL-4):
  // same fraction of the strip after the same seconds at N=100 and N=1300.
  {
    simInit(*sim, 1, &PalRainbow, 42, 100);
    float start100 = sim->inst->st.posF;
    bool fwd = sim->inst->st.inc > 0;
    simRunSeconds(*sim, 2.0f, 0.02f);
    float frac100 = ((sim->inst->st.posF - start100) / 100.0f) * (fwd ? 1.0f : -1.0f);

    simInit(*sim, 1, &PalRainbow, 42, 1300);
    assert((sim->inst->st.inc > 0) == fwd); // same seed -> same direction at any N
    float start1300 = sim->inst->st.posF;
    simRunSeconds(*sim, 2.0f, 0.02f);
    float frac1300 = ((sim->inst->st.posF - start1300) / 1300.0f) * (fwd ? 1.0f : -1.0f);
    assert(frac100 > 0.0f && frac100 - frac1300 < 0.01f && frac1300 - frac100 < 0.01f);
    // Absolute pin: 2 s at sweepSec=6 travels 1/3 of the strip. Changing the
    // coefficient must turn this red (it did not before this test existed).
    assert(frac1300 > 0.31f && frac1300 < 0.36f);
  }

  // Palette phases stay bounded over long simulated uptime (wrap at the
  // exact semantic period; unbounded float phase would lose precision).
  {
    simInit(*sim, 9, &PalRainbow, 42); // Aurora: wrap 512
    simRunSeconds(*sim, 20.0f, 0.03f);
    assert(sim->inst->st.phaseF >= 0.0f && sim->inst->st.phaseF < 512.0f);

    simInit(*sim, 10, &PalRainbow, 42); // WarmHug: wrap 1536
    simRunSeconds(*sim, 40.0f, 0.04f);
    assert(sim->inst->st.phaseF >= 0.0f && sim->inst->st.phaseF < 1536.0f);

    simInit(*sim, 12, &PalRainbow, 42); // Heartbeat: wrap 1280
    simRunSeconds(*sim, 30.0f, 0.025f);
    assert(sim->inst->st.phaseF >= 0.0f && sim->inst->st.phaseF < 1280.0f);
  }

  // VideoFrame bounds.
  VideoFrame vf;
  vf.clear();
  assert(eq(vf.at(-1, 0), Color(0)));
  assert(eq(vf.at(VIDEO_WIDTH, 0), Color(0)));
  vf.set(1, 2, Color(0x112233));
  assert(eq(vf.at(1, 2), Color(0x112233)));
  vf.set(999, 999, Color(0xFFFFFF)); // must not crash (ASan)
}

static void testSpeedAndCalibrateAssembler()
{
  // clampSpeed: default range, edges, out-of-range and NaN.
  assert(clampSpeed(1.0f) == 1.0f);
  assert(clampSpeed(0.25f) == 0.25f);
  assert(clampSpeed(4.0f) == 4.0f);
  assert(clampSpeed(2.5f) == 2.5f);
  assert(clampSpeed(0.0f) == kSpeedMin);
  assert(clampSpeed(0.1f) == kSpeedMin);
  assert(clampSpeed(-3.0f) == kSpeedMin);
  assert(clampSpeed(99.0f) == kSpeedMax);
  assert(clampSpeed(1e30f) == kSpeedMax);
  float nan = 0.0f / 0.0f;
  assert(clampSpeed(nan) == kSpeedDefault);

  using R = CalibrateBodyAssembler::AppendResult;
  const char *body = "[{\"r_width\":10}]";
  size_t blen = std::strlen(body);

  // Chunked: complete only after the last chunk, bytes reassembled in order.
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, 5, 0, blen) == R::Incomplete);
    assert(!a.complete() && a.length() == 0);
    assert(a.append((const uint8_t *)body + 5, 5, 5, blen) == R::Incomplete);
    assert(a.append((const uint8_t *)body + 10, blen - 10, 10, blen) == R::Complete);
    assert(a.complete() && a.length() == blen);
    assert(std::memcmp(a.text(), body, blen) == 0);
  }
  // Single chunk (immediate body, as before B13).
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, blen, 0, blen) == R::Complete);
    assert(a.length() == blen);
  }
  // Oversize total -> rejected, and stays rejected until reset.
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, blen, 0, CalibrateBodyAssembler::kMaxSize + 1) == R::Rejected);
    assert(a.failed && !a.complete());
    assert(a.append((const uint8_t *)body, blen, 0, blen) == R::Rejected); // latched
    a.reset();
    assert(a.append((const uint8_t *)body, blen, 0, blen) == R::Complete); // reuse after reset
  }
  // Gap / out-of-order chunk -> rejected.
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, 5, 0, blen) == R::Incomplete);
    assert(a.append((const uint8_t *)body + 10, blen - 10, 10, blen) == R::Rejected);
  }
  // Index 0 restarts a fresh body (new request).
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, 5, 0, blen) == R::Incomplete);
    assert(a.append((const uint8_t *)body, blen, 0, blen) == R::Complete);
    assert(a.length() == blen);
  }
  // Chunk extending past the declared total -> rejected.
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, blen + 1, 0, blen) == R::Rejected);
  }
  // Zero total -> rejected.
  {
    CalibrateBodyAssembler a;
    assert(a.append((const uint8_t *)body, 0, 0, 0) == R::Rejected);
  }
}

int main()
{
  testColor();
  testPalettes();
  testValidate();
  testSpeedAndCalibrateAssembler();
  testRng();
  testRegistry();
  testEffectContracts();
  testPeriodIndependence();
  testInvariants();
  std::printf("host tests OK\n");
  return 0;
}
