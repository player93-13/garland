#include "anim.h"
#include "color.h"
#include "palette.h"

#define DUST_LENGTH 20
void Anim::animPixieDust_SetUp() {
    phase = 0;
    curColor = palette->getPalColor(rngb());
    prevColor = palette->getPalColor(rngb());
    inc = random(2)*2-1;
    if (inc > 0) {
        phase = -DUST_LENGTH/2;
    } else {
        phase = LEDS_ALL + DUST_LENGTH/2;
    }
    glowSetUp();
}

void Anim::animPixieDust_Run() {

    if (inc > 0) {
        for (int i=0;i<LEDS_ALL;i++) {
            leds[i] = (i > phase) ? prevColor : curColor;
            glowForEachLed(i);
        }
        phase++;
        if (phase >= 4*LEDS_ALL) {
            phase = -DUST_LENGTH/2;
            prevColor = curColor;
            curColor = palette->getPalColor(rngb());     
        }
    } else {
        for (int i=0;i<LEDS_ALL;i++) {
            leds[i] = (i < phase) ? prevColor : curColor;
            glowForEachLed(i);
        }
        phase--;
        if (phase <= -3*LEDS_ALL) {
            phase = LEDS_ALL + DUST_LENGTH/2;
            prevColor = curColor;
            byte x = 0;
            while (prevColor.isCloseTo(curColor) && x++ < 50) 
            { 
              curColor = palette->getPalColor(rngb());     
            }
        }
    }
    glowRun();

    applySparkleBand(leds, phase, DUST_LENGTH, sparkleColor);

}
