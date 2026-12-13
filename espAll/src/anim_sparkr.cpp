#include "anim.h"

void Anim::animSparkr_SetUp() {
    glowSetUp();
    phase = 0;
    curColor = palette->getPalColor(rngb());
    prevColor = palette->getPalColor(rngb());
    fxInitPositions(positions);
    fxShufflePositions(positions);
}

void Anim::animSparkr_Run() {
    for (int i=0;i<LEDS_ALL;i++) {
        uint16_t pos = positions[i];

        if(i > phase)
        {
          leds[pos] = prevColor;
          glowForEachLed(pos);
        } 
        else if(i > (phase - 2))
        {
          leds[pos] = sparkleColor;
        } 
        else
        {
          leds[pos] = curColor;
          glowForEachLed(pos);
        }
    }
    glowRun();

    if (phase > LEDS_ALL) {
        if (random(SPARK_PROB) == 0) {
          int n = LEDS_ALL / 256 + 1;
          for(int i = 0; i < n; i++)
          {
            int k = (int)rngb() * LEDS_ALL / 256;
            leds[k] = sparkleColor;
          }
        }    
    }

    phase++;
    if (phase > 2*LEDS_ALL) {
        phase = 0;
        prevColor = curColor;
        byte x = 0;
        while (prevColor.isCloseTo(curColor) && x++ < 50) { 
          curColor = palette->getPalColor(rngb());     
        }
        fxShufflePositions(positions);
    }
}
