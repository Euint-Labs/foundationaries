#ifndef FND_EL_H
#define FND_EL_H

#include "fnd_art.h"

typedef struct { fu8 r, g, b; } el_rgb_t;
typedef struct { el_rgb_t light, lit, shade, deep; } el_wall_t;
#define EL_DAY   0
#define EL_DAWN  1
#define EL_DUSK  2
#define EL_NIGHT 3

typedef struct { fu8 * px; fu8 * mask; fi32 w, h, ground, phase; } el_cv_t;

#define EL_WALLS 6

extern el_wall_t const EL_WALL[ EL_WALLS ];

void el_sky( el_cv_t * c );
void el_block( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, fi32 d, el_wall_t const * k );
void el_terrace( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, fi32 d, fi32 steps, el_wall_t const * k );
void el_cantilever( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 reach, fi32 h, el_wall_t const * k );
void el_colonnade( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, fi32 bays, el_wall_t const * k );
void el_loggia( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );
void el_bridge( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );
void el_stair( el_cv_t * c, fi32 x, fi32 y, fi32 run, fi32 rise, fi32 dir, el_wall_t const * k );
void el_zigzag( el_cv_t * c, fi32 x, fi32 y, fi32 run, fi32 rise, el_wall_t const * k );
void el_balcony( el_cv_t * c, fi32 x, fi32 y, fi32 w, el_wall_t const * k );
void el_door( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );
void el_oculus( el_cv_t * c, fi32 cx, fi32 cy, fi32 r, el_wall_t const * k );
void el_slots( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );
void el_lattice( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );
void el_awning( el_cv_t * c, fi32 x, fi32 y, fi32 w, el_wall_t const * k );
void el_pergola( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );
void el_dome( el_cv_t * c, fi32 cx, fi32 base, fi32 r, el_wall_t const * k );
void el_tank( el_cv_t * c, fi32 x, fi32 base, fi32 w, fi32 h, el_wall_t const * k );
void el_belvedere( el_cv_t * c, fi32 x, fi32 base, fi32 w, fi32 h, el_wall_t const * k );
void el_cypress( el_cv_t * c, fi32 x, fi32 base, fi32 h );
void el_potted( el_cv_t * c, fi32 x, fi32 base, fi32 r );
void el_pool( el_cv_t * c, fi32 x, fi32 w );
void el_foundation( el_cv_t * c, fi32 x, fi32 w, fi32 depth );
void el_sphere( el_cv_t * c, fi32 cx, fi32 cy, fi32 r, fu32 hue );
void el_finish( el_cv_t * c );
void el_bodies( el_cv_t * c, fi32 masked );
void el_clear_edges( el_cv_t * c );
void el_column( el_cv_t * c, fi32 x, fi32 top, fi32 bottom );
void el_bracket( el_cv_t * c, fi32 x, fi32 y, fi32 len, fi32 dir );
void el_basin( el_cv_t * c, fi32 x, fi32 w );
void el_parapet( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 rail, el_wall_t const * k );
void el_rect( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_rgb_t k );
void el_cupola( el_cv_t * c, fi32 cx, fi32 base, fi32 r, el_wall_t const * k );
void el_band( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k );

#endif
