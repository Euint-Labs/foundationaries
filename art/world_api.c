#include "fnd_compose.h"

#define EXPORT( name ) __attribute__( ( export_name( name ) ) )
#define WW 2400
#define WH 1200
#define ROWS 6
#define HORIZON 640
#define QUAY 1120

void * memset( void * dst, int c, unsigned long n ) {
  fu8 * d = (fu8 *)dst;
  while( n-- ) *d++ = (fu8)c;
  return dst;
}

void * memcpy( void * dst, void const * src, unsigned long n ) {
  fu8 * d = (fu8 *)dst;
  fu8 const * s = (fu8 const *)src;
  while( n-- ) *d++ = *s++;
  return dst;
}

static fc_piece_t g_piece;
static fu8 g_px[ FC_W * FC_H_MAX * 4 ];
static fu8 g_pmask[ FC_W * FC_H_MAX ];
static fu8 g_world[ WW * WH * 4 ];
static el_cv_t g_cv = { g_world, 0, WW, WH, HORIZON, EL_DAY };

static el_rgb_t const SEA_FAR = { 0x7F, 0xC3, 0xDD }, SEA = { 0x3F, 0x8F, 0xB8 }, SEA_DEEP = { 0x2A, 0x6A, 0x93 }, FOAM = { 0xCF, 0xEC, 0xF5 };
static el_rgb_t const WALL = { 0xE9, 0xD3, 0xAE }, WALL_TOP = { 0xF5, 0xE6, 0xCB }, WALL_SHADE = { 0xC9, 0xAA, 0x7C }, WALL_LINE = { 0xDC, 0xC3, 0x9A };
static el_rgb_t const STONE = { 0xD9, 0xC6, 0xA6 }, STONE_SHADE = { 0xA8, 0x93, 0x73 }, QUAY_STONE = { 0xBF, 0xA8, 0x86 };
static el_rgb_t const HULL = { 0xC8, 0x55, 0x3D }, HULL_DARK = { 0x7A, 0x2E, 0x22 }, SAIL = { 0xFB, 0xF6, 0xEC };

static fi32 base_of( fi32 k ) { return QUAY - 60 - k * 95; }
static fi32 half_of( fi32 k ) { return 1080 - k * 145; }
static fi32 scale_of( fi32 k ) { return 340 - k * 35; }
static fi32 spacing_of( fi32 k ) { return FC_W * scale_of( k ) * 55 / 100000; }
static fi32 cap_of( fi32 k ) { return 2 * half_of( k ) / spacing_of( k ); }

static fu32 mixw( fu32 h ) { h ^= h >> 16; h *= 0x7FEB352DU; h ^= h >> 15; h *= 0x846CA68BU; h ^= h >> 16; return h; }

EXPORT( "world_ptr" )   fu8 * world_ptr( void )     { return g_world; }
EXPORT( "world_w" )     fi32 world_w( void )        { return WW; }
EXPORT( "world_h" )     fi32 world_h( void )        { return WH; }
EXPORT( "rows" )        fi32 rows( void )           { return ROWS; }
EXPORT( "floor_ptr" )   fu8 * floor_ptr( fu32 i )   { return (fu8 *)&g_piece.f[ i < FND_MAX_FLOORS ? i : 0U ]; }
EXPORT( "floor_size" )  fu32 floor_size( void )     { return (fu32)sizeof( fc_floor_t ); }
EXPORT( "set_count" )   void set_count( fu32 n )    { g_piece.n = n < FND_MAX_FLOORS ? n : FND_MAX_FLOORS; }
EXPORT( "set_foundation" ) void set_foundation( fu32 v ) { g_piece.foundation = v; }
EXPORT( "settle" )      void settle( void )         { fc_settle( &g_piece ); }
EXPORT( "phase_of" )    fi32 phase_of( fu32 hour )  { return fc_phase( hour ); }

EXPORT( "row_of" ) fi32 row_of( fi32 slot ) {
  for( fi32 k = 0; k < ROWS; k++ ) { if( slot < cap_of( k ) ) return k; slot -= cap_of( k ); }
  return -1;
}

static fi32 plot_x( fi32 slot, fi32 * k_out ) {
  fi32 k = 0;
  while( k < ROWS && slot >= cap_of( k ) ) { slot -= cap_of( k ); k++; }
  *k_out = k;
  fi32 j = ( k & 1 ) ? cap_of( k ) - 1 - slot : slot;
  return WW / 2 - half_of( k ) + spacing_of( k ) * j + spacing_of( k ) / 2;
}

EXPORT( "world_begin" ) void world_begin( fi32 phase ) {
  el_cv_t * c = &g_cv;
  c->phase = phase;
  c->ground = HORIZON;
  el_sky( c );
  el_bodies( c, 0 );
  for( fi32 y = HORIZON; y < WH; y++ ) {
    fi32 t = y - HORIZON;
    el_rgb_t k = t < 40 ? SEA_FAR : t < 200 ? SEA : SEA_DEEP;
    el_rect( c, 0, y, WW, 1, k );
  }
  for( fi32 i = 0; i < 260; i++ ) {
    fu32 h = mixw( (fu32)i * 2654435761U );
    fi32 x = (fi32)( h % WW ), y = HORIZON + 6 + (fi32)( ( h >> 12 ) % 400 );
    el_rect( c, x, y, 10 + (fi32)( h >> 24 ) % 20, 2, FOAM );
  }
}

EXPORT( "world_row" ) void world_row( fi32 k ) {
  el_cv_t * c = &g_cv;
  fi32 top = base_of( k ), bottom = k == 0 ? QUAY : base_of( k - 1 );
  fi32 x0 = WW / 2 - half_of( k ) - 40, x1 = WW / 2 + half_of( k ) + 40;
  el_rect( c, x0, top, x1 - x0, bottom - top, WALL );
  for( fi32 y = top + 18; y < bottom; y += 16 ) el_rect( c, x0, y, x1 - x0, 1, WALL_LINE );
  el_rect( c, x1 - 14, top, 14, bottom - top, WALL_SHADE );
  el_rect( c, x0 - 4, top - 6, x1 - x0 + 8, 8, WALL_TOP );
  el_rect( c, x0 - 4, top + 2, x1 - x0 + 8, 4, WALL_SHADE );
  fi32 wall_h = bottom - top;
  for( fi32 x = x0 + 24; x < x1 - 40; x += 34 ) {
    fu32 h = mixw( (fu32)( k * 100003 + x ) );
    fu32 kind = h % 6U;
    el_wall_t const * kw = &EL_WALL[ ( h >> 8 ) % 6U ];
    if( kind == 0U && wall_h >= 40 ) el_door( c, x, bottom - 30, 16, 26, kw );
    else if( kind == 1U && wall_h >= 40 ) { el_door( c, x, bottom - 30, 18, 26, kw ); el_awning( c, x - 6, bottom - 44, 30, &EL_WALL[ ( h >> 12 ) % 2U ] ); }
    else if( kind == 2U && wall_h >= 50 ) { el_rect( c, x, top + wall_h / 3, 8, 10, kw->deep ); el_rect( c, x + 14, top + wall_h / 3, 8, 10, kw->deep ); }
    else if( kind == 3U && wall_h >= 50 ) el_door( c, x + 4, top + 14, 12, 18, kw );
  }
  if( k > 0 ) {
    for( fi32 s = 0; s < 2; s++ ) {
      fu32 h = mixw( (fu32)( k * 7 + s ) );
      fi32 sx = x0 + 60 + (fi32)( h % (fu32)( x1 - x0 - 200 ) ), rise = bottom - top - 6;
      el_stair( c, sx, top + 6, rise, rise, ( h >> 8 ) & 1U ? 1 : -1, &EL_WALL[ 4 ] );
    }
  }
  if( k == 0 ) {
    el_rect( c, 0, QUAY, WW, 22, QUAY_STONE );
    el_rect( c, 0, QUAY, WW, 4, WALL_TOP );
    el_rect( c, 0, QUAY + 18, WW, 4, STONE_SHADE );
    for( fi32 i = 0; i < 3; i++ ) {
      fi32 bx = 200 + i * 760, by = QUAY + 48;
      el_rect( c, bx, by, 90, 14, HULL );
      el_rect( c, bx + 8, by + 14, 74, 6, HULL_DARK );
      el_rect( c, bx + 40, by - 60, 4, 60, STONE_SHADE );
      for( fi32 r = 0; r < 50; r++ ) el_rect( c, bx + 44, by - 58 + r, r * 2 / 3, 1, SAIL );
    }
  }
}

static fi32 composite( fi32 cx, fi32 base, fi32 sp, fi32 h, fi32 ground ) {
  fi32 tw = FC_W * sp / 1000, th = ground * sp / 1000, left = cx - tw / 2, top = base - th, high = base;
  for( fi32 ty = 0; ty < th; ty++ ) {
    fi32 wy = top + ty;
    if( wy < 0 || wy >= WH ) continue;
    fi32 sy0 = ty * 1000 / sp, sy1 = ( ty + 1 ) * 1000 / sp;
    if( sy1 <= sy0 ) sy1 = sy0 + 1;
    if( sy1 > ground ) sy1 = ground;
    for( fi32 tx = 0; tx < tw; tx++ ) {
      fi32 wx = left + tx;
      if( wx < 0 || wx >= WW ) continue;
      fi32 sx0 = tx * 1000 / sp, sx1 = ( tx + 1 ) * 1000 / sp;
      if( sx1 <= sx0 ) sx1 = sx0 + 1;
      fu32 r = 0U, g = 0U, b = 0U, n = 0U, all = 0U;
      for( fi32 sy = sy0; sy < sy1; sy++ ) for( fi32 sx = sx0; sx < sx1 && sx < FC_W; sx++ ) {
        all++;
        if( g_pmask[ sy * FC_W + sx ] == 2U ) continue;
        fu8 const * q = g_px + ( sy * FC_W + sx ) * 4;
        r += q[ 0 ]; g += q[ 1 ]; b += q[ 2 ]; n++;
      }
      if( !n || n * 2U < all ) continue;
      fu8 * o = g_world + ( wy * WW + wx ) * 4;
      o[ 0 ] = (fu8)( r / n ); o[ 1 ] = (fu8)( g / n ); o[ 2 ] = (fu8)( b / n ); o[ 3 ] = 255U;
      if( wy < high && tx > tw / 4 && tx < tw * 3 / 4 ) high = wy;
    }
  }
  (void)h;
  return high;
}

EXPORT( "plot_cx" ) fi32 plot_cx( fi32 slot ) { fi32 k; return plot_x( slot, &k ); }
EXPORT( "plot_base" ) fi32 plot_base( fi32 slot ) { fi32 k; plot_x( slot, &k ); return k < ROWS ? base_of( k ) : -1; }
EXPORT( "plot_span" ) fi32 plot_span( fi32 slot ) { fi32 k; plot_x( slot, &k ); return k < ROWS ? spacing_of( k ) : 0; }

EXPORT( "world_place" ) fi32 world_place( fi32 slot ) {
  fi32 k, cx = plot_x( slot, &k );
  if( k >= ROWS ) return -1;
  fi32 sp = scale_of( k ), base = base_of( k );
  fi32 h = fc_height( &g_piece );
  el_cv_t cv = { g_px, g_pmask, FC_W, h, 0, EL_DAY };
  fc_render( &g_piece, &cv, g_cv.phase, 1 );
  fi32 high = composite( cx, base, sp, h, cv.ground );
  if( g_piece.foundation ) {
    fi32 bw = spacing_of( k ) * 6 / 10, rows = 1;
    for( fu32 f = g_piece.foundation / 300U; f > 1U && rows < 10; f /= 2U ) rows++;
    fi32 bottom = k == 0 ? QUAY : base_of( k - 1 ), yy = base + 6;
    for( fi32 r = 0; r < rows && yy + 8 < bottom - 4; r++, yy += 9 ) {
      for( fi32 x = cx - bw / 2 + ( r & 1 ) * 6; x < cx + bw / 2; x += 13 ) {
        el_rect( &g_cv, x, yy, 12, 8, STONE );
        el_rect( &g_cv, x, yy + 7, 12, 1, STONE_SHADE );
      }
    }
  }
  fu32 hsh = mixw( (fu32)slot * 977U + 13U );
  if( ( hsh & 7U ) == 0U ) el_cypress( &g_cv, cx + spacing_of( k ) / 2, base, 60 * sp / 340 + (fi32)( hsh >> 8 ) % 30 );
  return high;
}
