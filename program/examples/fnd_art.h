#ifndef FND_ART_H
#define FND_ART_H

typedef unsigned char  fu8;
typedef unsigned int   fu32;
typedef int            fi32;

#define FND_W          40
#define FND_H          64
#define FND_GROUND     5
#define FND_MAX_FLOORS 64U

#ifndef FND_WIDEN
#define FND_WIDEN 4U
#endif
#ifndef FND_REACH
#define FND_REACH 6U
#endif
#ifndef FND_BEND
#define FND_BEND 3
#endif

#define FND_PX_BG     0U
#define FND_PX_INK    1U
#define FND_PX_MID    2U
#define FND_PX_LIGHT  3U
#define FND_PX_DARK   4U
#define FND_PX_GROUND 5U
#define FND_PX_ACCENT 6U

typedef struct {
  fi32 x;
  fi32 dx;
  fu32 w;
  fu32 tex;
  fu32 lights;
} fnd_floor_t;

typedef struct {
  fu32        n;
  fu32        accent;
  fnd_floor_t f[ FND_MAX_FLOORS ];
} fnd_tower_t;

void fnd_reset( fnd_tower_t * t );
void fnd_add( fnd_tower_t * t, fu8 const assertion[ 64 ], fu8 const producer[ 32 ] );
fi32 fnd_lean( fnd_tower_t const * t );
void fnd_render( fnd_tower_t const * t, fu8 * px );

#endif
