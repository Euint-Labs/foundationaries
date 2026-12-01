#ifndef FND_COMPOSE_H
#define FND_COMPOSE_H

#include "fnd_el.h"

#define FC_W 640
#define FC_H 1024
#define FC_H_MAX 2800

typedef struct {
  fu8  sig[ 64 ];
  fu8  producer[ 32 ];
  fu8  hash[ 32 ];
  fu32 hour;
  fi32 x;
  fu32 w;
  fi32 dx;
} fc_floor_t;

typedef struct {
  fu32       n;
  fu32       foundation;
  fc_floor_t f[ FND_MAX_FLOORS ];
} fc_piece_t;

fi32 fc_phase( fu32 hour );
void fc_settle( fc_piece_t * p );
fi32 fc_height( fc_piece_t const * p );
void fc_render( fc_piece_t const * p, el_cv_t * c, fi32 phase, fi32 orb );
void fc_frame( fu8 const * src, fi32 sh, fu8 * dst );

#endif
