#include "fnd_el.h"

el_wall_t const EL_WALL[ EL_WALLS ] = {
  { { 0xE0, 0x73, 0x58 }, { 0xC8, 0x55, 0x3D }, { 0x9B, 0x3B, 0x2A }, { 0x5E, 0x22, 0x1A } },
  { { 0xF7, 0xB6, 0xA3 }, { 0xEE, 0x9A, 0x85 }, { 0xC9, 0x70, 0x5E }, { 0x7A, 0x3A, 0x30 } },
  { { 0xF8, 0xE6, 0xC6 }, { 0xEF, 0xD5, 0xAD }, { 0xC9, 0xAA, 0x7C }, { 0x6E, 0x55, 0x3A } },
  { { 0xAE, 0xC1, 0xA9 }, { 0x93, 0xA8, 0x8F }, { 0x6C, 0x82, 0x69 }, { 0x34, 0x45, 0x36 } },
  { { 0xFB, 0xF6, 0xEC }, { 0xEE, 0xE6, 0xD8 }, { 0xC7, 0xBB, 0xA6 }, { 0x6A, 0x5E, 0x4E } },
  { { 0xF0, 0xC0, 0x66 }, { 0xE3, 0xA7, 0x3B }, { 0xB5, 0x7E, 0x24 }, { 0x6B, 0x45, 0x12 } },
};

static el_rgb_t blend( el_rgb_t a, el_rgb_t b, fi32 t, fi32 of ) {
  el_rgb_t c;
  c.r = (fu8)( ( a.r * ( of - t ) + b.r * t ) / of );
  c.g = (fu8)( ( a.g * ( of - t ) + b.g * t ) / of );
  c.b = (fu8)( ( a.b * ( of - t ) + b.b * t ) / of );
  return c;
}

static el_rgb_t const SKY_TOP = { 0x86, 0xC0, 0xE2 }, SKY_LOW = { 0xD9, 0xEE, 0xF7 };
static el_rgb_t const NIGHT_TOP = { 0x16, 0x1C, 0x3A }, NIGHT_LOW = { 0x3A, 0x3F, 0x6B };
static el_rgb_t const DAWN_TOP = { 0x7F, 0x8F, 0xC9 }, DAWN_LOW = { 0xF6, 0xC1, 0xB4 };
static el_rgb_t const DUSKY_TOP = { 0x4B, 0x3F, 0x7A }, DUSKY_LOW = { 0xF3, 0x9A, 0x5B };
static el_rgb_t const DAWN_TINT = { 0xE8, 0xB4, 0xC8 }, DUSK_TINT = { 0xF0, 0x8A, 0x4A };
static el_rgb_t const GROUND = { 0xEA, 0xD2, 0xAC }, GROUND_SHADE = { 0xD2, 0xB4, 0x88 };
static el_rgb_t const TRIM = { 0xFB, 0xF6, 0xEC }, TRIM_SHADE = { 0xC7, 0xBB, 0xA6 };
static el_rgb_t const LEAF = { 0x4E, 0x7A, 0x4F }, LEAF_SHADE = { 0x2F, 0x52, 0x37 }, LEAF_LIGHT = { 0x76, 0x9E, 0x6B };
static el_rgb_t const WATER = { 0x4F, 0xA3, 0xC7 }, WATER_LIGHT = { 0x9F, 0xD8, 0xEC }, WATER_DEEP = { 0x2E, 0x6E, 0x93 };
static el_rgb_t const EARTH[ 3 ] = { { 0xB9, 0x8A, 0x5C }, { 0x9A, 0x6E, 0x47 }, { 0x7D, 0x56, 0x38 } };
static el_rgb_t const STONE = { 0xD9, 0xC6, 0xA6 }, STONE_SHADE = { 0xA8, 0x93, 0x73 };
static el_rgb_t const LAMP = { 0xFF, 0xD9, 0x7A };
static el_rgb_t const ORB[ 4 ][ 3 ] = {
  { { 0x7F, 0xE0, 0xD4 }, { 0x2B, 0xB3, 0xA6 }, { 0x17, 0x74, 0x6B } },
  { { 0xFF, 0xD7, 0x80 }, { 0xF0, 0xB2, 0x3A }, { 0xB0, 0x78, 0x18 } },
  { { 0xFF, 0xA0, 0x88 }, { 0xF0, 0x6A, 0x4F }, { 0xA8, 0x3B, 0x27 } },
  { { 0x8E, 0xA6, 0xFF }, { 0x3A, 0x5B, 0xD9 }, { 0x1F, 0x33, 0x8C } },
};

static el_rgb_t sky_at( el_cv_t const * c, fi32 y ) {
  fi32 t = y < 0 ? 0 : y > c->ground ? c->ground : y;
  if( c->phase == EL_NIGHT ) return blend( NIGHT_TOP, NIGHT_LOW, t, c->ground );
  if( c->phase == EL_DAWN ) return blend( DAWN_TOP, DAWN_LOW, t, c->ground );
  if( c->phase == EL_DUSK ) return blend( DUSKY_TOP, DUSKY_LOW, t, c->ground );
  return blend( SKY_TOP, SKY_LOW, t, c->ground );
}

static el_rgb_t const DUSK = { 0x1A, 0x1F, 0x3D };

#define TAG_SURFACE 0U
#define TAG_LAMP    1U
#define TAG_SKY     2U

static void put( el_cv_t * c, fi32 x, fi32 y, el_rgb_t k, fu8 tag ) {
  if( x < 0 || y < 0 || x >= c->w || y >= c->h ) return;
  fu8 * p = c->px + ( y * c->w + x ) * 4;
  p[ 0 ] = k.r; p[ 1 ] = k.g; p[ 2 ] = k.b; p[ 3 ] = 255U;
  if( c->mask ) c->mask[ y * c->w + x ] = tag;
}

static void sky_dot( el_cv_t * c, fi32 x, fi32 y, el_rgb_t k ) { put( c, x, y, k, (fu8)TAG_SKY ); }

static void dot( el_cv_t * c, fi32 x, fi32 y, el_rgb_t k ) {
  int lamp = k.r == LAMP.r && k.g == LAMP.g && k.b == LAMP.b;
  if( lamp && c->phase >= EL_DUSK ) { put( c, x, y, k, (fu8)TAG_LAMP ); return; }
  el_rgb_t t = k;
  if( c->phase == EL_NIGHT ) t = blend( k, DUSK, 11, 20 );
  else if( c->phase == EL_DAWN ) t = blend( k, DAWN_TINT, 2, 10 );
  else if( c->phase == EL_DUSK ) t = blend( k, DUSK_TINT, 3, 10 );
  put( c, x, y, t, (fu8)TAG_SURFACE );
}

static void rect( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_rgb_t k ) {
  for( fi32 j = y; j < y + h; j++ ) for( fi32 i = x; i < x + w; i++ ) dot( c, i, j, k );
}

static void arch_fill( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_rgb_t k, fi32 sky ) {
  fi32 r = w / 2;
  for( fi32 j = y; j < y + h; j++ ) {
    for( fi32 i = x; i < x + w; i++ ) {
      fi32 dy = j - ( y + r ), dx = 2 * ( i - x ) - ( w - 1 );
      if( dy < 0 && dx * dx + 4 * dy * dy > w * w ) continue;
      if( sky ) sky_dot( c, i, j, sky_at( c, j ) );
      else dot( c, i, j, k );
    }
  }
}

static void disc( el_cv_t * c, fi32 cx, fi32 cy, fi32 r, el_rgb_t k ) {
  for( fi32 j = cy - r; j <= cy + r; j++ ) for( fi32 i = cx - r; i <= cx + r; i++ ) {
    fi32 dx = i - cx, dy = j - cy;
    if( dx * dx + dy * dy <= r * r ) dot( c, i, j, k );
  }
}

static el_rgb_t window_tone( el_cv_t const * c, el_wall_t const * k ) {
  return c->phase >= EL_DUSK ? LAMP : k->deep;
}

void el_sky( el_cv_t * c ) {
  for( fi32 y = 0; y < c->h; y++ ) {
    for( fi32 x = 0; x < c->w; x++ ) {
      if( y < c->ground ) sky_dot( c, x, y, sky_at( c, y ) );
      else dot( c, x, y, GROUND );
    }
  }
}

void el_block( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, fi32 d, el_wall_t const * k ) {
  rect( c, x, y, w, h, k->lit );
  rect( c, x + w, y, d, h, k->shade );
  rect( c, x, y, w, 2, k->light );
  rect( c, x, y, 2, h, k->light );
  if( y + h >= c->ground ) rect( c, x + w + d, c->ground, h / 3 + 6, 6, GROUND_SHADE );
}

void el_terrace( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, fi32 d, fi32 steps, el_wall_t const * k ) {
  fi32 sw = w / steps, sh = h / ( steps + 1 );
  for( fi32 s = 0; s < steps; s++ ) {
    fi32 top = y + s * sh, left = x + s * sw;
    el_block( c, left, top, w - s * sw, h - s * sh, d, k );
    if( s > 0 ) rect( c, left, top, 6, h - s * sh, k->shade );
  }
}

void el_cantilever( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 reach, fi32 h, el_wall_t const * k ) {
  fi32 slab = 14, soffit = 7, span = w + reach;
  rect( c, x + w + 8, c->ground, reach + 14, 7, GROUND_SHADE );
  rect( c, x, y, span, slab, k->lit );
  rect( c, x, y, span, 3, k->light );
  rect( c, x + span, y, 9, slab, k->shade );
  rect( c, x + w, y + slab, reach + 9, soffit, k->deep );
  rect( c, x + w, y + slab + soffit, 5, 10, blend( k->deep, k->shade, 1, 2 ) );
  fi32 col = x + span - 16, top = y + slab + soffit, bottom = y + h;
  rect( c, col, top, 6, bottom - top, TRIM );
  rect( c, col + 6, top, 3, bottom - top, TRIM_SHADE );
  rect( c, col - 2, bottom - 4, 12, 4, TRIM_SHADE );
  for( fi32 i = x + w + 2; i < x + span; i += 6 ) rect( c, i, y - 11, 2, 11, TRIM );
  rect( c, x + w, y - 13, reach, 3, TRIM );
}

void el_colonnade( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, fi32 bays, el_wall_t const * k ) {
  el_block( c, x, y, w, h, 8, k );
  fi32 pier = 6, gap = ( w - pier * ( bays + 1 ) ) / bays, ah = h - 10;
  for( fi32 b = 0; b < bays; b++ ) {
    fi32 ax = x + pier + b * ( gap + pier );
    arch_fill( c, ax, y + 10, gap, ah, k->deep, 0 );
    rect( c, ax + gap - 4, y + 10 + gap / 2, 4, ah - gap / 2, blend( k->deep, k->shade, 1, 3 ) );
  }
  rect( c, x, y + 6, w, 2, k->shade );
}

void el_loggia( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  el_block( c, x, y, w, h, 8, k );
  fi32 ix = x + w / 6, iw = w * 2 / 3, iy = y + h / 5, ih = h * 3 / 5;
  rect( c, ix, iy, iw, ih, blend( k->lit, k->shade, 2, 3 ) );
  rect( c, ix + iw - 8, iy, 8, ih, k->lit );
  rect( c, ix, iy, 6, ih, k->shade );
  rect( c, ix, iy, iw, 8, k->deep );
  for( fi32 j = 0; j < ih / 2; j++ ) rect( c, ix + 6, iy + 8 + j, iw / 2 - j > 0 ? iw / 2 - j : 0, 1, blend( k->shade, k->deep, 1, 3 ) );
  fi32 dw = iw / 4, dx = ix + iw / 2 - dw / 2;
  arch_fill( c, dx, iy + ih / 3, dw, ih * 2 / 3, window_tone( c, k ), 0 );
  rect( c, ix - 4, iy + ih, iw + 8, 4, k->light );
  rect( c, ix - 4, iy + ih + 4, iw + 8, 3, k->shade );
  for( fi32 i = ix; i < ix + iw; i += 5 ) rect( c, i, iy + ih - 12, 2, 12, TRIM );
  rect( c, ix, iy + ih - 14, iw, 3, TRIM );
}

void el_bridge( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  el_block( c, x, y, w, h, 8, k );
  fi32 aw = w - 24;
  arch_fill( c, x + 12, y + 14, aw, h - 14, k->deep, 1 );
  rect( c, x, y + 8, w, 3, k->shade );
}

void el_stair( el_cv_t * c, fi32 x, fi32 y, fi32 run, fi32 rise, fi32 dir, el_wall_t const * k ) {
  fi32 steps = rise / 14;
  if( steps < 3 ) steps = 3;
  fi32 tread = run / steps, step_h = rise / steps;
  for( fi32 s = 0; s < steps; s++ ) {
    fi32 hgt = ( s + 1 ) * step_h;
    fi32 sx = dir > 0 ? x + run - ( s + 1 ) * tread : x + s * tread;
    if( dir < 0 ) hgt = ( s + 1 ) * step_h;
    fi32 sy = y + rise - hgt;
    rect( c, sx, sy, tread, hgt, k->lit );
    rect( c, sx, sy, tread, 2, k->light );
    rect( c, dir > 0 ? sx + tread - 1 : sx, sy, 1, step_h, k->shade );
  }
  rect( c, x, y + rise - 3, run, 3, k->shade );
}

void el_zigzag( el_cv_t * c, fi32 x, fi32 y, fi32 run, fi32 rise, el_wall_t const * k ) {
  fi32 half = rise / 2;
  el_stair( c, x, y + half, run, half, 1, k );
  rect( c, x + run - 4, y + half - 2, 16, 6, k->lit );
  rect( c, x + run - 4, y + half + 4, 16, 3, k->shade );
  el_stair( c, x + 8, y, run - 8, half, -1, k );
  rect( c, x + 6, y, 2, rise, TRIM_SHADE );
}

void el_balcony( el_cv_t * c, fi32 x, fi32 y, fi32 w, el_wall_t const * k ) {
  rect( c, x - 6, y, w + 12, 5, k->light );
  rect( c, x - 6, y + 5, w + 12, 4, k->shade );
  rect( c, x - 2, y + 9, w + 4, 6, blend( k->shade, k->deep, 1, 2 ) );
  for( fi32 i = x - 6; i < x + w + 6; i += 5 ) rect( c, i, y - 14, 2, 14, TRIM );
  rect( c, x - 6, y - 16, w + 12, 3, TRIM );
  rect( c, x - 6, y - 13, w + 12, 1, TRIM_SHADE );
}

void el_door( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  arch_fill( c, x - 4, y - 4, w + 8, h + 4, k->light, 0 );
  arch_fill( c, x, y, w, h, window_tone( c, k ), 0 );
  rect( c, x, y + w / 2, 3, h - w / 2, blend( window_tone( c, k ), k->shade, 1, 2 ) );
  rect( c, x - 6, y + h, w + 12, 4, k->light );
  rect( c, x - 6, y + h + 4, w + 12, 3, k->shade );
}

void el_oculus( el_cv_t * c, fi32 cx, fi32 cy, fi32 r, el_wall_t const * k ) {
  disc( c, cx + 2, cy + 2, r + 3, k->shade );
  disc( c, cx, cy, r + 3, k->light );
  for( fi32 j = cy - r; j <= cy + r; j++ ) for( fi32 i = cx - r; i <= cx + r; i++ ) {
    fi32 dx = i - cx, dy = j - cy;
    if( dx * dx + dy * dy <= r * r ) { if( c->phase >= EL_DUSK ) dot( c, i, j, LAMP ); else sky_dot( c, i, j, sky_at( c, j ) ); }
  }
  for( fi32 j = cy - r; j <= cy; j++ ) for( fi32 i = cx - r; i <= cx + r; i++ ) {
    fi32 dx = i - cx, dy = j - cy;
    if( dx * dx + dy * dy <= r * r && dx * dx + dy * dy > ( r - 3 ) * ( r - 3 ) && dx < 0 ) dot( c, i, j, k->shade );
  }
}

void el_slots( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  for( fi32 i = x; i + 4 <= x + w; i += 10 ) {
    rect( c, i, y, 4, h, window_tone( c, k ) );
    rect( c, i + 4, y, 2, h, k->light );
    rect( c, i, y + h, 6, 2, k->shade );
  }
}

void el_lattice( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  rect( c, x - 3, y - 3, w + 6, h + 6, k->light );
  rect( c, x, y, w, h, k->deep );
  for( fi32 j = y; j < y + h; j += 6 ) for( fi32 i = x + ( ( ( j - y ) / 6 ) & 1 ) * 3; i < x + w; i += 6 ) rect( c, i, j, 3, 3, c->phase >= EL_DUSK ? LAMP : k->lit );
}

void el_awning( el_cv_t * c, fi32 x, fi32 y, fi32 w, el_wall_t const * k ) {
  for( fi32 row = 0; row < 12; row++ ) {
    fi32 off = row / 2;
    for( fi32 i = 0; i < w + off; i++ ) dot( c, x - off / 2 + i, y + row, ( ( i / 8 ) & 1 ) ? TRIM : k->lit );
  }
  for( fi32 i = 0; i < w + 6; i += 8 ) disc( c, x - 3 + i + 4, y + 12, 3, ( ( i / 8 ) & 1 ) ? TRIM : k->lit );
  rect( c, x - 3, y + 15, w + 6, 6, blend( k->shade, k->deep, 1, 3 ) );
}

void el_pergola( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  for( fi32 i = x; i < x + w; i += 14 ) rect( c, i, y, 4, h, TRIM );
  rect( c, x - 6, y, w + 8, 4, TRIM );
  for( fi32 i = x - 4; i < x + w + 2; i += 7 ) rect( c, i, y - 3, 3, 3, TRIM_SHADE );
  for( fi32 i = x; i < x + w; i += 7 ) rect( c, i + 6, y + h, 4, 3, k->shade );
  for( fi32 i = x; i < x + w; i += 9 ) disc( c, i + 3, y - 2, 4, LEAF );
}

void el_dome( el_cv_t * c, fi32 cx, fi32 base, fi32 r, el_wall_t const * k ) {
  for( fi32 j = base - r; j < base; j++ ) for( fi32 i = cx - r; i <= cx + r; i++ ) {
    fi32 dx = i - cx, dy = j - base;
    fi32 d2 = dx * dx + dy * dy;
    if( d2 > r * r ) continue;
    el_rgb_t tone = dx < -r / 3 ? k->light : dx < r / 3 ? k->lit : k->shade;
    if( ( dx + 2 * dy + 400 ) % 23 == 0 ) tone = blend( tone, k->shade, 1, 3 );
    dot( c, i, j, tone );
  }
  rect( c, cx - r - 4, base, 2 * r + 8, 5, k->light );
  rect( c, cx - r - 4, base + 5, 2 * r + 8, 3, k->shade );
  rect( c, cx - 3, base - r - 10, 6, 10, k->lit );
  disc( c, cx, base - r - 12, 4, k->light );
}

void el_tank( el_cv_t * c, fi32 x, fi32 base, fi32 w, fi32 h, el_wall_t const * k ) {
  fi32 legs = h / 2, top = base - h;
  rect( c, x + 4, base - legs, 4, legs, TRIM_SHADE );
  rect( c, x + w - 8, base - legs, 4, legs, TRIM_SHADE );
  for( fi32 j = 0; j < legs; j += 8 ) rect( c, x + 4, base - legs + j, w - 8, 2, TRIM_SHADE );
  rect( c, x, top + 6, w, h - legs - 6, k->lit );
  rect( c, x + w * 2 / 3, top + 6, w / 3, h - legs - 6, k->shade );
  rect( c, x, top + 6, 3, h - legs - 6, k->light );
  arch_fill( c, x - 2, top, w + 4, 12, k->shade, 0 );
}

void el_belvedere( el_cv_t * c, fi32 x, fi32 base, fi32 w, fi32 h, el_wall_t const * k ) {
  fi32 top = base - h;
  rect( c, x - 6, top, w + 12, 6, k->light );
  rect( c, x - 6, top + 6, w + 12, 3, k->shade );
  fi32 cols = 3, gap = ( w - 4 * ( cols + 1 ) ) / cols;
  for( fi32 i = 0; i <= cols; i++ ) rect( c, x + i * ( gap + 4 ), top + 9, 4, h - 9, k->lit );
  for( fi32 i = 0; i < cols; i++ ) arch_fill( c, x + 4 + i * ( gap + 4 ), top + 9, gap, h - 9, k->deep, 1 );
  for( fi32 i = 0; i < 5; i++ ) rect( c, x + w / 2 - 10 + i * 2, top - 8 + i * 2, 20 - i * 4, 2, k->shade );
}

void el_cypress( el_cv_t * c, fi32 x, fi32 base, fi32 h ) {
  fi32 w = h / 4;
  for( fi32 j = 0; j < h; j++ ) {
    fi32 half;
    if( j < h / 3 ) half = ( w * j ) / ( 2 * ( h / 3 ) );
    else half = w / 2 - ( ( j - h / 3 ) * w ) / ( 6 * h );
    if( half < 1 ) half = 1;
    for( fi32 i = -half; i <= half; i++ ) dot( c, x + i, base - h + j, i < -half / 3 ? LEAF_LIGHT : i > half / 3 ? LEAF_SHADE : LEAF );
  }
  rect( c, x - 1, base, 3, 4, EARTH[ 2 ] );
  rect( c, x + 2, base, h / 3, 4, GROUND_SHADE );
}

void el_potted( el_cv_t * c, fi32 x, fi32 base, fi32 r ) {
  rect( c, x - r / 2, base - r / 2, r, r / 2, EL_WALL[ 0 ].lit );
  rect( c, x + r / 4, base - r / 2, r / 4, r / 2, EL_WALL[ 0 ].shade );
  rect( c, x - 1, base - r / 2 - r / 2, 3, r / 2, EARTH[ 2 ] );
  disc( c, x, base - r - r / 2, r, LEAF_SHADE );
  disc( c, x - 2, base - r - r / 2 - 2, r - 2, LEAF );
  disc( c, x - r / 3, base - r - r / 2 - r / 3, r / 3, LEAF_LIGHT );
}

void el_pool( el_cv_t * c, fi32 x, fi32 w ) {
  fi32 y = c->ground + 7, h = c->h - y - 8;
  rect( c, x - 4, y - 4, w + 8, h + 8, STONE );
  rect( c, x - 4, y + h + 1, w + 8, 3, STONE_SHADE );
  rect( c, x, y, w, h, WATER );
  rect( c, x, y, w, 4, WATER_DEEP );
  rect( c, x, y + 4, 3, h - 4, WATER_DEEP );
  for( fi32 r = 0; r < 3; r++ ) for( fi32 i = x + 8 + r * 11; i < x + w - 10; i += 26 ) rect( c, i, y + 8 + r * 5, 12, 2, WATER_LIGHT );
}

void el_foundation( el_cv_t * c, fi32 x, fi32 w, fi32 depth ) {
  fi32 g = c->ground;
  for( fi32 y = g; y < c->h; y++ ) {
    fi32 band = ( y - g ) / 26;
    el_rgb_t k = EARTH[ band > 2 ? 2 : band ];
    for( fi32 i = 0; i < c->w; i++ ) dot( c, i, y, k );
  }
  rect( c, 0, g, c->w, 3, GROUND_SHADE );
  fi32 rows = depth / 12;
  for( fi32 r = 0; r < rows; r++ ) {
    fi32 yy = g + 4 + r * 12, off = ( r & 1 ) * 10;
    for( fi32 i = x - 8 + off; i < x + w + 8; i += 20 ) {
      rect( c, i, yy, 18, 10, STONE );
      rect( c, i, yy + 8, 18, 2, STONE_SHADE );
      rect( c, i + 16, yy, 2, 10, STONE_SHADE );
    }
  }
  fi32 bottom = g + 4 + rows * 12;
  rect( c, x - 12, bottom, w + 24, 4, STONE_SHADE );
  if( rows >= 3 ) {
    fi32 cw = w / 3 < 90 ? w / 3 : 90, ch = rows >= 6 ? 5 * 12 - 8 : rows * 12 - 16;
    fi32 cx = x + w - cw - 16, cy = bottom - ch - 6;
    arch_fill( c, cx - 4, cy - 4, cw + 8, ch + 4, STONE_SHADE, 0 );
    arch_fill( c, cx, cy, cw, ch, WATER_DEEP, 0 );
    rect( c, cx + 3, cy + ch / 2, cw - 6, ch / 2, WATER );
    rect( c, cx + 3, cy + ch / 2, cw - 6, 3, WATER_LIGHT );
  }
  if( rows >= 6 ) {
    fi32 vh = 4 * 12 - 4, vy = g + 8, vw = 30, count = ( w / 2 ) / ( vw + 10 );
    if( count < 1 ) count = 1;
    for( fi32 k = 0; k < count; k++ ) {
      fi32 vx = x + 12 + k * ( vw + 10 );
      arch_fill( c, vx - 3, vy - 3, vw + 6, vh + 3, STONE_SHADE, 0 );
      arch_fill( c, vx, vy, vw, vh, EARTH[ 2 ], 0 );
      rect( c, vx + vw / 2 - 2, vy + vw / 2 + 2, 4, 6, LAMP );
      rect( c, vx + 3, vy + vh - 4, vw - 6, 4, STONE_SHADE );
    }
  }
  if( rows >= 9 ) {
    fi32 jy = bottom - 34;
    for( fi32 k = 0; k < 5; k++ ) {
      fi32 jx = x + 14 + k * 22;
      disc( c, jx, jy + 14, 9, EL_WALL[ 0 ].lit );
      disc( c, jx - 2, jy + 12, 4, EL_WALL[ 0 ].light );
      rect( c, jx - 4, jy, 8, 6, EL_WALL[ 0 ].shade );
      rect( c, jx - 5, jy + 22, 10, 3, EL_WALL[ 0 ].shade );
    }
  }
}

void el_sphere( el_cv_t * c, fi32 cx, fi32 cy, fi32 r, fu32 hue ) {
  el_rgb_t const * o = ORB[ hue & 3U ];
  for( fi32 j = cy - r; j <= cy + r; j++ ) for( fi32 i = cx - r; i <= cx + r; i++ ) {
    fi32 dx = i - cx, dy = j - cy;
    if( dx * dx + dy * dy > r * r ) continue;
    fi32 lx = dx + r / 3, ly = dy + r / 3;
    el_rgb_t k = o[ 1 ];
    if( lx * lx + ly * ly < ( r * r ) / 5 ) k = o[ 0 ];
    else if( dx + dy > r / 2 ) k = o[ 2 ];
    dot( c, i, j, k );
  }
}

static fu32 hash2( fi32 x, fi32 y ) {
  fu32 h = (fu32)x * 0x9E3779B1U ^ (fu32)y * 0x85EBCA77U;
  h ^= h >> 15; h *= 0x2C1B3C6DU; h ^= h >> 12;
  return h;
}

#define GLOW_CAP ( 640 * 2800 )
static fu8 g_dist[ GLOW_CAP ];

void el_bodies( el_cv_t * c, fi32 masked ) {
  if( c->phase == EL_DAY ) return;
  el_rgb_t const MOON = { 0xF4, 0xEE, 0xD6 }, STAR = { 0xE8, 0xE6, 0xF2 };
  el_rgb_t const SUN_DAWN = { 0xFF, 0xE6, 0xB8 }, SUN_DUSK = { 0xFF, 0x9E, 0x52 };
  fi32 night = c->phase == EL_NIGHT;
  fi32 mx = night ? c->w - 52 : c->phase == EL_DAWN ? 40 : c->w - 40, my = night ? 40 : c->ground - 34, mr = night ? 11 : 16;
  if( c->w > 1200 ) { mx = night ? c->w * 4 / 5 : c->phase == EL_DAWN ? c->w / 8 : c->w * 7 / 8; my = night ? 70 : c->ground - 60; mr = night ? 20 : 32; }
  for( fi32 y = 0; y < c->ground; y++ ) {
    for( fi32 x = 0; x < c->w; x++ ) {
      if( masked && c->mask[ y * c->w + x ] != TAG_SKY ) continue;
      fi32 dx = x - mx, dy = y - my, ex = x - mx - mr / 2, ey = y - my + mr / 4;
      fi32 inside = dx * dx + dy * dy <= mr * mr;
      if( night && inside && ex * ex + ey * ey > mr * mr ) put( c, x, y, MOON, (fu8)TAG_SKY );
      else if( !night && inside ) put( c, x, y, c->phase == EL_DAWN ? SUN_DAWN : SUN_DUSK, (fu8)TAG_SKY );
      else if( night && y < c->ground * 3 / 5 && hash2( x, y ) % 700U == 0U ) put( c, x, y, STAR, (fu8)TAG_SKY );
    }
  }
}

void el_finish( el_cv_t * c ) {
  if( c->phase == EL_DAY || !c->mask ) return;
  el_bodies( c, 1 );
  if( c->phase == EL_DAWN || c->w * c->h > GLOW_CAP ) return;
  el_rgb_t const WARM = { 0xF2, 0xA0, 0x55 };
  fi32 night = c->phase == EL_NIGHT, R = night ? 12 : 8, n = c->w * c->h;
  for( fi32 i = 0; i < n; i++ ) g_dist[ i ] = 255U;
  for( fi32 y = 0; y < c->h; y++ ) {
    for( fi32 x = 0; x < c->w; x++ ) {
      if( c->mask[ y * c->w + x ] != TAG_LAMP ) continue;
      for( fi32 j = y - R; j <= y + R; j++ ) {
        if( j < 0 || j >= c->h ) continue;
        for( fi32 i = x - R; i <= x + R; i++ ) {
          if( i < 0 || i >= c->w ) continue;
          fi32 d = ( i - x < 0 ? x - i : i - x ) + ( j - y < 0 ? y - j : j - y );
          if( d <= R && (fu8)d < g_dist[ j * c->w + i ] ) g_dist[ j * c->w + i ] = (fu8)d;
        }
      }
    }
  }
  for( fi32 i = 0; i < n; i++ ) {
    if( g_dist[ i ] > (fu8)R || c->mask[ i ] != TAG_SURFACE ) continue;
    fu8 * p = c->px + i * 4;
    el_rgb_t cur = { p[ 0 ], p[ 1 ], p[ 2 ] };
    el_rgb_t lit = blend( cur, WARM, ( R - (fi32)g_dist[ i ] ) * ( night ? 9 : 6 ), R * 20 );
    p[ 0 ] = lit.r; p[ 1 ] = lit.g; p[ 2 ] = lit.b;
  }
}

void el_column( el_cv_t * c, fi32 x, fi32 top, fi32 bottom ) {
  if( bottom <= top ) return;
  rect( c, x, top, 7, bottom - top, TRIM );
  rect( c, x + 7, top, 3, bottom - top, TRIM_SHADE );
  rect( c, x - 2, top, 14, 4, TRIM_SHADE );
  rect( c, x - 2, bottom - 4, 14, 4, TRIM_SHADE );
}

void el_band( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_wall_t const * k ) {
  rect( c, x, y, w, h, k->shade );
}

void el_bracket( el_cv_t * c, fi32 x, fi32 y, fi32 len, fi32 dir ) {
  for( fi32 t = 0; t < len; t++ ) {
    fi32 px = x + dir * t, py = y + len - t;
    rect( c, px, py - 3, 3, 5, TRIM );
    rect( c, px + ( dir > 0 ? 3 : -2 ), py - 2, 2, 5, TRIM_SHADE );
  }
  rect( c, dir > 0 ? x : x - len, y, len, 3, TRIM_SHADE );
}

void el_basin( el_cv_t * c, fi32 x, fi32 w ) {
  fi32 g = c->ground, depth = 58;
  rect( c, x - 7, g - 4, w + 14, 6, STONE );
  rect( c, x - 7, g + 2, w + 14, depth + 4, STONE_SHADE );
  rect( c, x, g + 2, w, depth - 4, WATER );
  for( fi32 j = 0; j < depth / 2; j++ ) rect( c, x, g + depth / 2 + j, w, 1, blend( WATER, WATER_DEEP, j, depth / 2 ) );
  rect( c, x, g + 2, w, 4, WATER_LIGHT );
  for( fi32 s0 = 0; s0 < 3; s0++ ) rect( c, x, g + 8 + s0 * 12, 14 + ( 2 - s0 ) * 10, 10, blend( STONE, WATER, 1, 3 ) );
  for( fi32 r = 0; r < 3; r++ ) for( fi32 i = x + 30 + r * 13; i < x + w - 14; i += 30 ) rect( c, i, g + 12 + r * 8, 14, 2, WATER_LIGHT );
}

void el_parapet( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 rail, el_wall_t const * k ) {
  if( w <= 4 ) return;
  if( rail ) {
    for( fi32 i = x + 2; i < x + w - 1; i += 6 ) rect( c, i, y - 12, 2, 12, TRIM );
    rect( c, x, y - 14, w, 3, TRIM );
  } else {
    rect( c, x, y - 9, w, 9, k->lit );
    rect( c, x, y - 9, w, 2, k->light );
    rect( c, x, y - 2, w, 2, k->shade );
  }
}

void el_clear_edges( el_cv_t * c ) {
  for( fi32 y = 0; y < c->ground; y++ ) {
    for( fi32 x = 0; x < 3; x++ ) sky_dot( c, x, y, sky_at( c, y ) );
    for( fi32 x = c->w - 3; x < c->w; x++ ) sky_dot( c, x, y, sky_at( c, y ) );
  }
}

void el_rect( el_cv_t * c, fi32 x, fi32 y, fi32 w, fi32 h, el_rgb_t k ) {
  rect( c, x, y, w, h, k );
}

void el_cupola( el_cv_t * c, fi32 cx, fi32 base, fi32 r, el_wall_t const * k ) {
  fi32 dw = r * 2 - 6, dh = r;
  rect( c, cx - dw / 2, base - dh, dw, dh, k->lit );
  rect( c, cx + dw / 2 - dw / 4, base - dh, dw / 4, dh, k->shade );
  rect( c, cx - dw / 2, base - dh, 2, dh, k->light );
  for( fi32 i = cx - dw / 2 + 5; i + 3 < cx + dw / 2 - 3; i += 9 ) arch_fill( c, i, base - dh + 4, 5, dh - 8, window_tone( c, k ), 0 );
  rect( c, cx - r, base - dh - 4, r * 2, 4, k->light );
  el_dome( c, cx, base - dh - 4, r - 2, &EL_WALL[ 4 ] );
}
