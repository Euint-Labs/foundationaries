#include "fnd_art.h"

static fu32 mix( fu32 h ) {
  h ^= h >> 16; h *= 0x7FEB352DU; h ^= h >> 15; h *= 0x846CA68BU; h ^= h >> 16;
  return h;
}

static fu32 word( fu8 const * b, fu32 at ) {
  return (fu32)b[ at ] | ( (fu32)b[ at + 1U ] << 8 ) | ( (fu32)b[ at + 2U ] << 16 ) | ( (fu32)b[ at + 3U ] << 24 );
}

void fnd_reset( fnd_tower_t * t ) {
  fu8 * p = (fu8 *)t;
  for( fu32 i = 0U; i < (fu32)sizeof( fnd_tower_t ); i++ ) p[ i ] = 0U;
}

static void settle( fnd_tower_t * t ) {
  t->f[ 0 ].dx = 0;
  for( fu32 i = 1U; i < t->n; i++ ) {
    long mass = 0L, moment = 0L;
    for( fu32 j = i; j < t->n; j++ ) {
      mass += (long)t->f[ j ].w;
      moment += (long)t->f[ j ].w * ( 2L * (long)t->f[ j ].x + (long)t->f[ j ].w );
    }
    fnd_floor_t const * s = &t->f[ i - 1U ];
    long off = moment / mass - ( 2L * (long)s->x + (long)s->w );
    fi32 bend = (fi32)( off / FND_BEND );
    if( bend > 2 ) bend = 2;
    if( bend < -2 ) bend = -2;
    t->f[ i ].dx = s->dx + bend;
  }
}

void fnd_add( fnd_tower_t * t, fu8 const assertion[ 64 ], fu8 const producer[ 32 ] ) {
  if( t->n >= FND_MAX_FLOORS ) return;
  fu32 r = mix( word( assertion, 0U ) ), s = mix( word( assertion, 32U ) );
  fnd_floor_t f;
  f.dx = 0;
  if( t->n == 0U ) {
    f.w = 12U + r % 13U;
    f.x = (fi32)( ( (fu32)FND_W - f.w ) / 2U );
    t->accent = ( r >> 8 ) % 4U;
  } else {
    fnd_floor_t const * below = &t->f[ t->n - 1U ];
    f.w = 6U + r % 13U;
    if( f.w > below->w + FND_WIDEN ) f.w = below->w + FND_WIDEN;
    fu32 reach = below->w / FND_REACH;
    fi32 shift = (fi32)( ( r >> 8 ) % ( 2U * reach + 1U ) ) - (fi32)reach;
    fi32 axis = 2 * t->f[ 0 ].x + (fi32)t->f[ 0 ].w;
    fi32 centre = 2 * below->x + (fi32)below->w;
    fi32 pulled = centre - ( centre - axis ) / 2 + 2 * shift;
    f.x = ( pulled - (fi32)f.w ) / 2;
    if( f.x < 1 ) f.x = 1;
    if( f.x + (fi32)f.w > FND_W - 1 ) f.x = FND_W - 1 - (fi32)f.w;
  }
  f.lights = s;
  f.tex = mix( word( producer, 0U ) ) % 4U;
  t->f[ t->n ] = f;
  t->n++;
  settle( t );
}

fi32 fnd_lean( fnd_tower_t const * t ) {
  return t->n ? t->f[ t->n - 1U ].dx : 0;
}

static void put( fu8 * px, fi32 x, fi32 y, fu8 c ) {
  if( x >= 0 && y >= 0 && x < FND_W && y < FND_H ) px[ y * FND_W + x ] = c;
}

static fu8 texel( fu32 tex, fi32 lx, fi32 ly, fi32 w, fi32 h ) {
  if( ly == 0 || lx == 0 ) return (fu8)FND_PX_LIGHT;
  if( h >= 3 && ly == h - 1 ) return (fu8)FND_PX_DARK;
  if( tex == 1U && ( lx % 3 ) == 0 ) return (fu8)FND_PX_DARK;
  if( tex == 2U && ( ( lx + ly ) % 4 ) == 0 ) return (fu8)FND_PX_DARK;
  if( tex == 3U && lx >= w - 2 ) return (fu8)FND_PX_DARK;
  return (fu8)FND_PX_MID;
}

static void floor_fill( fu8 * px, fnd_floor_t const * f, fi32 y0, fi32 h ) {
  fi32 w = (fi32)f->w, body = h >= 4 ? h - 1 : h, x0 = f->x + f->dx;
  if( x0 < 1 ) x0 = 1;
  if( x0 + w > FND_W - 1 ) x0 = FND_W - 1 - w;
  for( fi32 ly = 0; ly < h; ly++ ) {
    for( fi32 lx = 0; lx < w; lx++ ) {
      fu8 c = ly == body ? (fu8)FND_PX_INK : texel( f->tex, lx, ly, w, body );
      put( px, x0 + lx, y0 + ly, c );
    }
  }
  if( body < 3 ) return;
  fi32 wy = y0 + body / 2;
  for( fi32 bay = 0; bay * 3 + 3 < w; bay++ ) {
    if( !( ( f->lights >> ( bay & 31 ) ) & 1U ) ) continue;
    fi32 wx = x0 + 2 + bay * 3;
    put( px, wx, wy, (fu8)FND_PX_ACCENT );
    if( body >= 4 ) put( px, wx, wy - 1, (fu8)FND_PX_ACCENT );
  }
}

static void outline( fu8 * px, fi32 ground ) {
  static fu8 solid[ FND_W * FND_H ];
  for( fi32 i = 0; i < FND_W * FND_H; i++ ) solid[ i ] = (fu8)( px[ i ] != FND_PX_BG && i < ground * FND_W );
  for( fi32 y = 0; y < ground; y++ ) {
    for( fi32 x = 0; x < FND_W; x++ ) {
      if( solid[ y * FND_W + x ] ) continue;
      fu32 touch = ( x > 0 && solid[ y * FND_W + x - 1 ] ) || ( x + 1 < FND_W && solid[ y * FND_W + x + 1 ] ) ||
                   ( y > 0 && solid[ ( y - 1 ) * FND_W + x ] ) || ( y + 1 < ground && solid[ ( y + 1 ) * FND_W + x ] );
      if( touch ) px[ y * FND_W + x ] = (fu8)FND_PX_INK;
    }
  }
}

void fnd_render( fnd_tower_t const * t, fu8 * px ) {
  for( fi32 i = 0; i < FND_W * FND_H; i++ ) px[ i ] = (fu8)FND_PX_BG;
  fi32 ground = FND_H - FND_GROUND;
  for( fi32 y = ground; y < FND_H; y++ ) for( fi32 x = 0; x < FND_W; x++ ) put( px, x, y, (fu8)( y == ground ? FND_PX_INK : FND_PX_GROUND ) );
  if( t->n == 0U ) return;
  fi32 h = ( ground - 3 ) / (fi32)t->n;
  if( h > 6 ) h = 6;
  if( h < 2 ) h = 2;
  fi32 y = ground;
  for( fu32 i = 0U; i < t->n; i++ ) {
    y -= h;
    floor_fill( px, &t->f[ i ], y, h );
  }
  outline( px, ground );
}
