#include "anim.h"

void fxOffSetup(EffectInstance &inst, Context &ctx)
{
  inst.st.startSec = ctx.nowSec;
  inst.st.timer = 0.0f;
  inst.st.inc = 0;
  for (int i = 0; i < ctx.n; i++)
    ctx.leds[i] = Color(0, 0, 0);
}

void fxOffRun(EffectInstance &inst, Context &ctx)
{
  // Formerly: inc++ per 20 ms frame, off=true after 500 frames (~10 s).
  inst.st.timer += ctx.dtSec * ctx.speed;
  inst.st.inc++;
  if (inst.st.timer > 10.0f && ctx.powerOff != nullptr)
    *ctx.powerOff = true;
}
