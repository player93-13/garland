#include "anim.h"

void Anim::animSparkrGrad_SetUp() {
    glowSetUp();
    phase = 0;
    curColorOffset = 127;
    prevColorOffset = 0;
    palCut = random(1,4);
    fxInitPositions(positions);
    fxShufflePositions(positions);
}

void Anim::animSparkrGrad_Run() {
    for (int i=0;i<LEDS_ALL;i++) {
        int pos = positions[i];

        leds[pos] = (i > phase)
            ? GetGradientColor(pos, prevColorOffset, palCut) 
            : (i > (phase - 2)) ? sparkleColor : GetGradientColor(pos, curColorOffset, palCut);
        glowForEachLed(pos);
    }
    glowRun();

    if (phase > LEDS_ALL) {
        if (random(SPARK_PROB) == 0) {
            int i = (int)rngb() * LEDS_ALL / 256;
            leds[i] = sparkleColor;
        }    
    }

    phase++;
    if (phase > 2*LEDS_ALL) {
        phase = 0;
        prevColorOffset = curColorOffset;
        curColorOffset = rngb();
        fxShufflePositions(positions);
    }
}
