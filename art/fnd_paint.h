#ifndef FND_PAINT_H
#define FND_PAINT_H

#include "fnd_art.h"

#define FP_W      320
#define FP_H      512
#define FP_GROUND 464
#define FP_UNIT   8

void fp_sky( fu8 * img, fi32 iw, fi32 ih );
void fp_bounds( fnd_tower_t const * t, fi32 * lo, fi32 * hi );
void fp_paint( fnd_tower_t const * t, fu8 * img, fi32 iw, fi32 ih, fi32 ox, fi32 with_orb );

#endif
