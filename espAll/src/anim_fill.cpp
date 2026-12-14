#include "anim.h"

void fxFillSetup(EffectInstance &inst, Context &ctx)
{
  (void)inst;
  inst.st.startSec = ctx.nowSec;
  Color c = ctx.palette ? ctx.palette->getPalColor(0) : Color(0);
  for (int i = 0; i < ctx.n; i++)
    ctx.leds[i] = c;
}

void fxFillRun(EffectInstance &inst, Context &ctx)
{
  (void)inst;
  (void)ctx;
}
