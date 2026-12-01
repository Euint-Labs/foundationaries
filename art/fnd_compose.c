#include "fnd_compose.h"

#define UNIT  ( FC_W / FND_W )

typedef struct { fi32 x, y, w, h, d; } fc_box_t;

static fu32 mixu( fu32 h ) {
  h ^= h >> 16; h *= 0x7FEB352DU; h ^= h >> 15; h *= 0x846CA68BU; h ^= h >> 16;
  return h;
}

static fu32 pick( fu8 const * b, fu32 at ) {
  return mixu( (fu32)b[ at ] | ( (fu32)b[ at + 1U ] << 8 ) | ( (fu32)b[ at + 2U ] << 16 ) | ( (fu32)b[ at + 3U ] << 24 ) );
}

static fi32 depth_of( fu32 foundation ) {
  if( !foundation ) return 0;
  fi32 depth = 24;
  for( fu32 f = foundation / 300U; f > 1U && depth < 156; f /= 2U ) depth += 12;
  return depth;
}

static fi32 band_of( fc_piece_t const * p ) {
  fi32 band = depth_of( p->foundation ) + 70;
  return band < 150 ? 150 : band;
}

fi32 fc_height( fc_piece_t const * p ) {
  fi32 h = 160 + band_of( p ) + (fi32)p->n * 52;
  if( h < FC_H ) h = FC_H;
  if( h > FC_H_MAX ) h = FC_H_MAX;
  return h;
}

fi32 fc_phase( fu32 hour ) {
  hour %= 24U;
  if( hour >= 5U && hour <= 7U ) return EL_DAWN;
  if( hour >= 8U && hour <= 16U ) return EL_DAY;
  if( hour >= 17U && hour <= 19U ) return EL_DUSK;
  return EL_NIGHT;
}

static el_wall_t const * wall_of( fc_floor_t const * f ) {
  static fu32 const WARM[ 3 ] = { 0U, 1U, 5U }, COOL[ 3 ] = { 2U, 3U, 4U };
  fu32 lean = pick( f->producer, 0U ) & 1U, roll = pick( f->hash, 4U ) % 10U, variant = pick( f->hash, 0U ) % 3U;
  fu32 family = roll < 7U ? lean : lean ^ 1U;
  return &EL_WALL[ family ? COOL[ variant ] : WARM[ variant ] ];
}

static fc_box_t box_of( fnd_tower_t const * t, fu32 i, fi32 ground, fi32 h ) {
  fnd_floor_t const * f = &t->f[ i ];
  fc_box_t b;
  b.w = (fi32)f->w * UNIT;
  b.x = ( f->x + f->dx ) * UNIT;
  if( b.x < UNIT ) b.x = UNIT;
  if( b.x + b.w > FC_W - 2 * UNIT ) b.x = FC_W - 2 * UNIT - b.w;
  b.h = h;
  b.y = ground - h * (fi32)( i + 1U );
  b.d = h / 6 < 8 ? 8 : h / 6;
  return b;
}

static fi32 surface_below( fc_box_t const * boxes, fu32 i, fi32 x, fi32 ground ) {
  for( fu32 j = i; j-- > 0U; ) if( x >= boxes[ j ].x && x < boxes[ j ].x + boxes[ j ].w + boxes[ j ].d ) return boxes[ j ].y;
  return ground;
}

static void facade( el_cv_t * c, fc_box_t b, fu32 r, el_wall_t const * k ) {
  fu32 kind = r % 8U;
  if( b.h < 40 && kind != 0U && kind != 6U ) kind = 7U;
  if( b.h < 64 && ( kind == 3U || kind == 5U ) ) kind = 2U;
  if( kind == 0U ) el_slots( c, b.x + b.w / 8, b.y + b.h / 4, b.w * 3 / 4, b.h / 2, k );
  else if( kind == 1U ) {
    fi32 r0 = ( b.h < b.w ? b.h : b.w ) / 4;
    el_oculus( c, b.x + b.w / 3 + (fi32)( ( r >> 8 ) % (fu32)( b.w / 3 + 1 ) ), b.y + b.h / 2, r0, k );
  } else if( kind == 2U || kind == 6U ) {
    fi32 dw = kind == 2U ? ( b.h / 3 < 40 ? b.h / 3 : 40 ) : 18, dh = kind == 2U ? b.h * 3 / 5 : b.h / 3;
    fi32 count = b.w / ( dw * 3 ) < 1 ? 1 : b.w / ( dw * 3 );
    if( count > 5 ) count = 5;
    fi32 gap = ( b.w - count * dw ) / ( count + 1 ), top = kind == 2U ? b.y + b.h - dh - 4 : b.y + b.h / 3;
    for( fi32 i = 0; i < count; i++ ) el_door( c, b.x + gap + i * ( dw + gap ), top, dw, dh, k );
  } else if( kind == 3U ) {
    fi32 bw = b.w / 2 < 120 ? b.w / 2 : 120;
    el_door( c, b.x + b.w / 2 - 16, b.y + b.h / 5, 32, b.h * 2 / 5, k );
    el_balcony( c, b.x + b.w / 2 - bw / 2, b.y + b.h * 3 / 5, bw, k );
  } else if( kind == 4U ) el_lattice( c, b.x + b.w / 4, b.y + b.h / 4, b.w / 2, b.h / 2, k );
  else if( kind == 5U ) {
    el_door( c, b.x + b.w / 2 - 18, b.y + b.h * 2 / 5, 36, b.h * 3 / 5 - 4, k );
    el_awning( c, b.x + b.w / 2 - 34, b.y + b.h / 4, 68, &EL_WALL[ ( r >> 4 ) % 2U ] );
  }
}

void fc_settle( fc_piece_t * p ) {
  static fnd_tower_t t;
  fnd_reset( &t );
  for( fu32 i = 0U; i < p->n; i++ ) fnd_add( &t, p->f[ i ].sig, p->f[ i ].producer );
  for( fu32 i = 0U; i < p->n; i++ ) { p->f[ i ].x = t.f[ i ].x; p->f[ i ].w = t.f[ i ].w; p->f[ i ].dx = t.f[ i ].dx; }
}

void fc_render( fc_piece_t const * p, el_cv_t * c, fi32 phase, fi32 orb ) {
  static fnd_tower_t t;
  static fc_box_t boxes[ FND_MAX_FLOORS ];
  fnd_reset( &t );
  t.n = p->n;
  for( fu32 i = 0U; i < p->n; i++ ) { t.f[ i ].x = p->f[ i ].x; t.f[ i ].w = p->f[ i ].w; t.f[ i ].dx = p->f[ i ].dx; }
  c->phase = phase >= 0 ? phase : p->n ? fc_phase( p->f[ p->n - 1U ].hour ) : EL_DAY;
  c->ground = c->h - band_of( p );
  el_sky( c );
  if( p->n == 0U ) { el_finish( c ); return; }

  fi32 ground = c->ground;
  fi32 h = ( ground - 160 ) / (fi32)p->n;
  if( h > 96 ) h = 96;
  if( h < 30 ) h = 30;
  for( fu32 i = 0U; i < p->n; i++ ) boxes[ i ] = box_of( &t, i, ground, h );

  fc_box_t base = boxes[ 0 ];
  if( p->foundation ) el_foundation( c, base.x, base.w, depth_of( p->foundation ) );

  fu32 founder = pick( p->f[ 0 ].sig, 8U );

  for( fu32 i = 0U; i < p->n; i++ ) {
    fc_box_t b = boxes[ i ];
    el_wall_t const * k = wall_of( &p->f[ i ] );
    fu32 r = pick( p->f[ i ].sig, 16U ), m = r % 16U;
    fi32 top_floor = i + 1U == p->n;
    if( i > 0U ) {
      fc_box_t s = boxes[ i - 1U ];
      if( b.x + 24 < s.x ) {
        fi32 bottom = surface_below( boxes, i, b.x + 10, ground );
        if( bottom - ( b.y + b.h ) <= 2 * h ) el_column( c, b.x + 10, b.y + b.h, bottom );
        else el_bracket( c, s.x, b.y + b.h, s.x - b.x < h ? s.x - b.x : h, -1 );
      }
      if( b.x + b.w - 24 > s.x + s.w + s.d ) {
        fi32 bottom = surface_below( boxes, i, b.x + b.w - 18, ground ), edge = s.x + s.w + s.d;
        if( bottom - ( b.y + b.h ) <= 2 * h ) el_column( c, b.x + b.w - 18, b.y + b.h, bottom );
        else el_bracket( c, edge, b.y + b.h, b.x + b.w - edge < h ? b.x + b.w - edge : h, 1 );
      }
    }
    if( m >= 8U && m <= 10U && top_floor && b.w >= 8 * UNIT ) el_terrace( c, b.x, b.y, b.w, b.h, b.d, 2 + (fi32)( m - 8U ) % 2, k );
    else if( ( m == 11U || m == 12U ) && b.h >= 48 ) el_colonnade( c, b.x, b.y, b.w, b.h, b.w / 56 < 2 ? 2 : b.w / 56, k );
    else if( m == 13U && b.h >= 56 && b.w >= 120 ) el_loggia( c, b.x, b.y, b.w, b.h, k );
    else if( m == 15U && b.h >= 56 && b.w >= 160 ) el_bridge( c, b.x, b.y, b.w, b.h, k );
    else {
      el_block( c, b.x, b.y, b.w, b.h, b.d, k );
      facade( c, b, r >> 4, k );
    }
    if( m == 14U && b.x + b.w + 90 < FC_W - UNIT ) {
      fi32 reach = b.w / 2 < 80 ? b.w / 2 : 80;
      fi32 bottom = surface_below( boxes, i + 1U, b.x + b.w + reach - 12, ground );
      el_cantilever( c, b.x, b.y, b.w, reach, bottom - b.y, k );
    }
    if( i > 0U ) {
      fc_box_t s = boxes[ i - 1U ];
      fi32 x0 = b.x + 6 > s.x ? b.x + 6 : s.x, x1 = b.x + b.w + b.d + 6 < s.x + s.w ? b.x + b.w + b.d + 6 : s.x + s.w;
      if( x1 > x0 ) el_band( c, x0, s.y, x1 - x0, h / 6 < 4 ? 4 : h / 6, wall_of( &p->f[ i - 1U ] ) );
      fu32 tr = pick( p->f[ i ].sig, 40U );
      el_wall_t const * sk = wall_of( &p->f[ i - 1U ] );
      fi32 lroof = b.x - s.x, rroof = s.x + s.w - ( b.x + b.w + b.d );
      if( lroof > 6 ) el_parapet( c, s.x, s.y, lroof, (fi32)( tr & 1U ), sk );
      if( rroof > 6 ) el_parapet( c, b.x + b.w + b.d, s.y, rroof, (fi32)( ( tr >> 1 ) & 1U ), sk );
      if( ( tr & 12U ) == 4U && rroof >= 90 && b.h >= 44 ) {
        fi32 aw = rroof - 20 < 100 ? rroof - 20 : 100, ah = b.h / 2 + 8;
        el_block( c, b.x + b.w + b.d + 6, s.y - ah, aw, ah, 6, sk );
        el_door( c, b.x + b.w + b.d + 6 + aw / 2 - 10, s.y - ah + ah / 3, 20, ah * 2 / 3 - 4, sk );
      } else if( ( tr & 12U ) == 8U && lroof >= 50 ) el_potted( c, s.x + lroof / 2, s.y, 14 );
      else if( ( tr & 12U ) == 12U && rroof >= 50 ) el_potted( c, b.x + b.w + b.d + rroof / 2, s.y, 12 );
      fu32 sr = pick( p->f[ i ].sig, 24U );
      if( ( sr & 1U ) && b.h >= 32 ) {
        fi32 left = b.x - s.x, right = s.x + s.w - ( b.x + b.w + b.d );
        fi32 run = b.h < 120 ? b.h : 120;
        if( left >= run && ( !( sr & 2U ) || right < run ) ) el_stair( c, b.x - run, b.y, run, b.h, -1, k );
        else if( right >= run ) el_stair( c, b.x + b.w + b.d, b.y, run, b.h, 1, k );
      }
    }
  }

  fc_box_t top = boxes[ p->n - 1U ];
  el_wall_t const * tk = wall_of( &p->f[ p->n - 1U ] );
  fu32 cr = pick( p->f[ p->n - 1U ].sig, 32U ), cap = cr % 7U;
  el_wall_t const * accent = &EL_WALL[ ( pick( p->f[ p->n - 1U ].sig, 36U ) & 1U ) ? 0U : 4U ];
  el_parapet( c, top.x, top.y, top.w, (fi32)( ( cr >> 8 ) & 1U ), tk );
  if( cap == 1U && top.w < 120 ) cap = 5U;
  if( cap == 3U && top.w < 140 ) cap = 5U;
  if( cap == 0U && top.w < 96 ) cap = 5U;
  if( ( cap == 2U || cap == 4U ) && top.w < 80 ) cap = 5U;
  if( cap == 5U && top.w < 48 ) cap = 6U;
  if( cap == 0U ) el_pergola( c, top.x + top.w / 8, top.y - 44, top.w * 3 / 4, 44, tk );
  else if( cap == 1U ) el_dome( c, top.x + top.w / 2, top.y - 6, top.w * 2 / 5 < 110 ? top.w * 2 / 5 : 110, accent );
  else if( cap == 2U ) el_tank( c, top.x + top.w * 2 / 3 - 30, top.y - 6, 60, 124, &EL_WALL[ 4 ] );
  else if( cap == 3U ) el_belvedere( c, top.x + top.w / 2 - top.w * 3 / 10, top.y - 6, top.w * 3 / 5 < 170 ? top.w * 3 / 5 : 170, 92, &EL_WALL[ 4 ] );
  else if( cap == 4U ) { el_potted( c, top.x + top.w / 4, top.y - 6, 22 ); el_potted( c, top.x + top.w * 3 / 4, top.y - 6, 17 ); el_potted( c, top.x + top.w / 2, top.y - 6, 13 ); }
  else if( cap == 5U ) el_cupola( c, top.x + top.w / 2, top.y - 6, top.w / 3 < 46 ? top.w / 3 : 46, accent );

  if( founder & 4U ) {
    fi32 left = base.x - 2 * UNIT, right = FC_W - ( base.x + base.w + base.d ) - 2 * UNIT;
    if( right >= 120 ) el_basin( c, base.x + base.w + base.d + 24, right - 24 < 260 ? right - 24 : 260 );
    else if( left >= 120 ) el_basin( c, 2 * UNIT, left - 24 < 260 ? left - 24 : 260 );
  }
  if( founder & 1U ) el_cypress( c, base.x > 90 ? base.x - 44 : base.x + base.w + base.d + 40, ground, 180 + (fi32)( founder >> 8 ) % 120 );
  if( founder & 2U ) el_cypress( c, base.x > 150 ? base.x - 96 : base.x + base.w + base.d + 92, ground, 130 + (fi32)( founder >> 12 ) % 80 );

  fi32 sr = 26, sx = top.x + top.w + top.d + 70, sy = top.y - 90;
  if( sx + sr > FC_W - 12 ) sx = top.x - 70;
  if( sy - sr < 20 ) sy = 20 + sr;
  if( orb ) el_sphere( c, sx, sy, sr, founder >> 16 );
  el_finish( c );
  el_clear_edges( c );
}

void fc_frame( fu8 const * src, fi32 sh, fu8 * dst ) {
  if( sh <= FC_H ) {
    for( fi32 i = 0; i < FC_W * FC_H * 4; i++ ) dst[ i ] = src[ i ];
    return;
  }
  fi32 dw = FC_W * FC_H / sh, ox = ( FC_W - dw ) / 2;
  for( fi32 y = 0; y < FC_H; y++ ) {
    fi32 y0 = y * sh / FC_H, y1 = ( y + 1 ) * sh / FC_H;
    if( y1 <= y0 ) y1 = y0 + 1;
    for( fi32 x = 0; x < FC_W; x++ ) {
      fi32 x0, x1;
      if( x < ox ) { x0 = 0; x1 = 1; }
      else if( x >= ox + dw ) { x0 = FC_W - 1; x1 = FC_W; }
      else { x0 = ( x - ox ) * FC_W / dw; x1 = ( x - ox + 1 ) * FC_W / dw; if( x1 <= x0 ) x1 = x0 + 1; }
      fu32 r = 0U, g = 0U, b = 0U, n = 0U;
      for( fi32 yy = y0; yy < y1; yy++ ) for( fi32 xx = x0; xx < x1; xx++ ) {
        fu8 const * q = src + ( yy * FC_W + xx ) * 4;
        r += q[ 0 ]; g += q[ 1 ]; b += q[ 2 ]; n++;
      }
      fu8 * o = dst + ( y * FC_W + x ) * 4;
      o[ 0 ] = (fu8)( r / n ); o[ 1 ] = (fu8)( g / n ); o[ 2 ] = (fu8)( b / n ); o[ 3 ] = 255U;
    }
  }
}
