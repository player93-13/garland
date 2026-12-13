#include "anim.h"
#include "config.h"
#include <cstring>
#include <cmath>

// часть гирлянды которая транспонируется на елку (1 / K)
#define GARL_WALL_K 4

struct Point
{
  Point(uint16_t x, uint16_t y)
  {
    X = x;
    Y = y;
  }

  Point()
  {
    X = 0;
    Y = 0;
  }

  uint16_t X;
  uint16_t Y;
};

// координаты строк в соотнесении кольцам гирлянды
static Point Garland[GARL];
static Point Star[STAR] =
    {
        Point(1, 2),
        Point(2, 3),
        Point(2, 2),
        Point(2, 1),
        Point(1, 1),
        Point(1, 3),
        Point(3, 4),
        Point(3, 1),
        Point(2, 0),
        Point(0, 1),
        Point(0, 4)};

extern TreeRound rounds[];
extern uint16_t rounds_count;

void TreeCalibrate()
{
  int offset = 0;
  uint16_t k = (VIDEO_WIDTH / GARL_WALL_K) - 1;
  for (uint16_t i = 0; i < rounds_count; i++)
  {
    uint16_t width = rounds[i].r_width;
    uint16_t azimuth = rounds[i].r_azimuth;
    uint16_t ypos = rounds[i].r_ypos;
    for (uint16_t j = 0; j < width; j++)
    {
      if(offset + j >= GARL) break;

      float angle = (azimuth - j) * 2.0 * PI / width + PI;
      uint16_t x = (uint16_t)round(((1.0 - cos(angle)) / 2.0) * k);
      Garland[offset + j] = Point(x, ypos);
    }

    offset += width;
  }
}

// Same wall serpentine mapping as Anim::showWallFrame(), on ctx buffers.
static void showWallFrameCtx(Context &ctx)
{
  int k = WALL_OFFSET;
  for (int i = 0; i < VIDEO_WIDTH; i++)
  {
    if (i % 2 == 0)
    {
      for (int j = 5; j < VIDEO_HEIGHT - 1; j++)
      {
        ctx.leds[k++] = ctx.video->at(i, j);
        if(k > ctx.n - 1) break;
      }
    }
    else
    {
      for (int j = VIDEO_HEIGHT - 1; j >= 0; j--)
      {
        ctx.leds[k++] = ctx.video->at(i, j);
        if(k > ctx.n - 1) break;
      }
    }
  }
}

void fxVideoSetup(EffectInstance &inst, Context &ctx)
{
  inst.st.startSec = ctx.nowSec;
  memset(ctx.leds, 0, sizeof(Color) * (size_t)ctx.n);
  memset(Garland, 0, sizeof(Point) * GARL);
  LoadCalibration();
  TreeCalibrate();
}

void fxVideoRun(EffectInstance &inst, Context &ctx)
{
  (void)inst;
  // занавес
  showWallFrameCtx(ctx);

  //елка
  for (uint16_t i = 0; i < GARL && (int)i < ctx.n; i++)
  {
    Point p = Garland[i];
    ctx.leds[i] = ctx.video->at(p.X, p.Y);
  }

  //звезда
  for (uint16_t i = 0; i < STAR; i++)
  {
    Point p = Star[i];
    int idx = (int)(i + GARL);
    if (idx < ctx.n)
      ctx.leds[idx] = ctx.video->at(p.X, p.Y);
  }
}
