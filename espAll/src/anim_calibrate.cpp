#include "anim.h"
#include "config.h"
#include "validate.h"
#include <cstring>

extern TreeRound rounds[];
extern uint16_t rounds_count;
static Color colrs[3] = {Color(0x800000), Color(0x000080), Color(0x008000)};

void fxCalibrateSetup(EffectInstance &inst, Context &ctx)
{
  inst.st.startSec = ctx.nowSec;
}

void fxCalibrateRun(EffectInstance &inst, Context &ctx)
{
  (void)inst;
  memset(ctx.leds, 0, sizeof(Color) * (size_t)ctx.n);
  ctx.video->clear();

  size_t index = 0;
  for (size_t i = 0; i < rounds_count; i++)
  {
    Color c = colrs[i % 3];
    for (size_t j = 0; j < rounds[i].r_width; j++)
    {
      if (!hasCapacity(index, (size_t)ctx.n))
        break;
      ctx.leds[index++] = j == rounds[i].r_azimuth ? Color(0xFFFFFF) : c;
    }

    int y = rounds[i].r_ypos;
    if (y > -1 && y < VIDEO_HEIGHT)
    {
      for (size_t k = 0; k < VIDEO_WIDTH; k++)
        ctx.video->set((int)k, y, c);
    }

    if (!hasCapacity(index, (size_t)ctx.n))
      break;
  }

  // Same wall serpentine mapping as Anim::showWallFrame(), on ctx buffers.
  int k = WALL_OFFSET;
  for (int i = 0; i < VIDEO_WIDTH; i++)
  {
    if (i % 2 == 0)
    {
      for (int j = 5; j < VIDEO_HEIGHT - 1; j++)
      {
        if (k < ctx.n)
          ctx.leds[k] = ctx.video->at(i, j);
        k++;
        if(k > ctx.n - 1) break;
      }
    }
    else
    {
      for (int j = VIDEO_HEIGHT - 1; j >= 0; j--)
      {
        if (k < ctx.n)
          ctx.leds[k] = ctx.video->at(i, j);
        k++;
        if(k > ctx.n - 1) break;
      }
    }
  }
}
