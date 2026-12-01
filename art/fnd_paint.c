#include "fnd_paint.h"

typedef struct { fu8 r, g, b; } fp_rgb_t;
typedef struct { fp_rgb_t lit, shade, deep; } fp_wall_t;

static fp_wall_t const WALLS[ 4 ] = {
  { { 0xC8, 0x55, 0x3D }, { 0x9B, 0x3B, 0x2A }, { 0x5E, 0x22, 0x1A } },
  { { 0xEE, 0x9A, 0x85 }, { 0xC9, 0x70, 0x5E }, { 0x7A, 0x3A, 0x30 } },
  { { 0xEF, 0xD5, 0xAD }, { 0xC9, 0xAA, 0x7C }, { 0x6E, 0x55, 0x3A } },
  { { 0x93, 0xA8, 0x8F }, { 0x6C, 0x82, 0x69 }, { 0x34, 0x45, 0x36 } },
};

static fp_rgb_t const ORBS[ 4 ][ 2 ] = {
  { { 0x2B, 0xB3, 0xA6 }, { 0x1A, 0x7F, 0x76 } },
  { { 0xF0, 0xB2, 0x3A }, { 0xC4, 0x86, 0x1E } },
  { { 0xF0, 0x6A, 0x4F }, { 0xBE, 0x45, 0x30 } },
  { { 0x3A, 0x5B, 0xD9 }, { 0x26, 0x3D, 0x9E } },
};

static fp_rgb_t const SKY_TOP = { 0x86, 0xC0, 0xE2 };
static fp_rgb_t const SKY_LOW = { 0xD9, 0xEE, 0xF7 };
static fp_rgb_t const GROUND = { 0xEA, 0xD2, 0xAC };
static fp_rgb_t const GROUND_SHADE = { 0xD2, 0xB4, 0x88 };

static fp_rgb_t sky_at( fi32 y ) {
  fi32 t = y * 256 / FP_GROUND;
  if( t < 0 ) t = 0;
  if( t > 256 ) t = 256;
  fp_rgb_t c;
  c.r = (fu8)( ( SKY_TOP.r * ( 256 - t ) + SKY_LOW.r * t ) / 256 );
  c.g = (fu8)( ( SKY_TOP.g * ( 256 - t ) + SKY_LOW.g * t ) / 256 );
  c.b = (fu8)( ( SKY_TOP.b * ( 256 - t ) + SKY_LOW.b * t ) / 256 );
  return c;
}

static void dot( fu8 * img, fi32 iw, fi32 ih, fi32 x, fi32 y, fp_rgb_t c ) {
  if( x < 0 || y < 0 || x >= iw || y >= ih ) return;
  fu8 * p = img + ( y * iw + x ) * 4;
  p[ 0 ] = c.r; p[ 1 ] = c.g; p[ 2 ] = c.b; p[ 3 ] = 255U;
}

static void rect( fu8 * img, fi32 iw, fi32 ih, fi32 x0, fi32 y0, fi32 w, fi32 h, fp_rgb_t c ) {
  for( fi32 y = y0; y < y0 + h; y++ ) for( fi32 x = x0; x < x0 + w; x++ ) dot( img, iw, ih, x, y, c );
}

static void arch( fu8 * img, fi32 iw, fi32 ih, fi32 x0, fi32 y0, fi32 w, fi32 h, fp_rgb_t c ) {
  fi32 r = w / 2;
  for( fi32 y = y0; y < y0 + h; y++ ) {
    for( fi32 x = x0; x < x0 + w; x++ ) {
      fi32 dy = y - ( y0 + r ), dx = 2 * ( x - x0 ) - ( w - 1 );
      if( dy < 0 && dx * dx + 4 * dy * dy > w * w ) continue;
      dot( img, iw, ih, x, y, c );
    }
  }
}

static void disc( fu8 * img, fi32 iw, fi32 ih, fi32 cx, fi32 cy, fi32 r, fp_rgb_t lit, fp_rgb_t shade, fi32 see_sky ) {
  for( fi32 y = cy - r; y <= cy + r; y++ ) {
    for( fi32 x = cx - r; x <= cx + r; x++ ) {
      fi32 dx = x - cx, dy = y - cy;
      if( dx * dx + dy * dy > r * r ) continue;
      if( see_sky ) dot( img, iw, ih, x, y, sky_at( y ) );
      else dot( img, iw, ih, x, y, dx + dy > 0 ? shade : lit );
    }
  }
}

void fp_sky( fu8 * img, fi32 iw, fi32 ih ) {
  for( fi32 y = 0; y < ih; y++ ) {
    fp_rgb_t c = y < FP_GROUND ? sky_at( y ) : GROUND;
    for( fi32 x = 0; x < iw; x++ ) dot( img, iw, ih, x, y, c );
  }
}

typedef struct { fi32 x, y, w, h, d; } fp_box_t;

static fi32 floor_h( fnd_tower_t const * t ) {
  fi32 h = ( FP_GROUND - 80 ) / (fi32)( t->n ? t->n : 1U );
  if( h > 60 ) h = 60;
  if( h < 16 ) h = 16;
  return h;
}

static fp_box_t box_of( fnd_tower_t const * t, fu32 i, fi32 ox ) {
  fnd_floor_t const * f = &t->f[ i ];
  fi32 ux = f->x + f->dx;
  if( ux < 1 ) ux = 1;
  if( ux + (fi32)f->w > FND_W - 1 ) ux = FND_W - 1 - (fi32)f->w;
  fi32 h = floor_h( t );
  fp_box_t b;
  b.x = ox + ux * FP_UNIT;
  b.w = (fi32)f->w * FP_UNIT;
  b.h = h;
  b.y = FP_GROUND - h * (fi32)( i + 1U );
  b.d = h >= 28 ? 12 : 8;
  return b;
}

void fp_bounds( fnd_tower_t const * t, fi32 * lo, fi32 * hi ) {
  *lo = FP_W;
  *hi = 0;
  for( fu32 i = 0U; i < t->n; i++ ) {
    fp_box_t b = box_of( t, i, 0 );
    fi32 steps = b.h / 8 < 2 ? 2 : b.h / 8;
    fi32 left = ( t->f[ i ].lights & 3U ) == 3U && ( ( t->f[ i ].lights >> 2 ) & 1U );
    fi32 right = ( t->f[ i ].lights & 3U ) == 3U && !left;
    fi32 l = b.x - ( left ? 8 * steps : 0 ), r = b.x + b.w + b.d + ( right ? 8 * steps : 0 );
    if( l < *lo ) *lo = l;
    if( r > *hi ) *hi = r;
  }
  if( *lo < 0 ) *lo = 0;
  if( *hi > FP_W ) *hi = FP_W;
  if( *hi <= *lo ) { *lo = FP_W / 2 - 20; *hi = FP_W / 2 + 20; }
}

static void openings( fnd_floor_t const * f, fp_box_t b, fp_wall_t const * wall, fu8 * img, fi32 iw, fi32 ih ) {
  fu32 bits = f->lights, motif = bits & 3U;
  fi32 inner = b.w - 16;
  if( inner < 16 ) return;
  if( motif == 0U && b.h >= 24 ) {
    fi32 count = 1 + (fi32)( ( bits >> 2 ) % 3U );
    fi32 aw = inner / ( 2 * count + 1 );
    if( aw < 8 ) aw = 8;
    if( aw > 28 ) aw = 28;
    fi32 ah = b.h * 7 / 10;
    fi32 gap = ( b.w - count * aw ) / ( count + 1 );
    for( fi32 k = 0; k < count; k++ ) arch( img, iw, ih, b.x + gap + k * ( aw + gap ), b.y + b.h - ah, aw, ah, wall->deep );
  } else if( motif == 1U && b.h >= 24 ) {
    fi32 r = ( b.h < b.w ? b.h : b.w ) / 3;
    fi32 span = b.w - 2 * r - 12;
    fi32 cx = b.x + r + 6 + ( span > 0 ? (fi32)( ( bits >> 2 ) % (fu32)span ) : 0 );
    disc( img, iw, ih, cx, b.y + b.h / 2, r, wall->deep, wall->deep, 1 );
  } else if( motif == 2U ) {
    fi32 sh = b.h / 2 < 8 ? 8 : b.h / 2;
    for( fi32 x = b.x + 10; x + 4 < b.x + b.w - 6; x += 12 + 2 * (fi32)( ( bits >> 4 ) % 3U ) ) rect( img, iw, ih, x, b.y + ( b.h - sh ) / 2, 4, sh, wall->deep );
  } else {
    fi32 left = ( bits >> 2 ) & 1U, steps = b.h / 8 < 2 ? 2 : b.h / 8;
    for( fi32 k = 0; k < steps; k++ ) {
      fi32 sx = left ? b.x - 8 * ( k + 1 ) : b.x + b.w + b.d + 8 * k;
      rect( img, iw, ih, sx, b.y + 8 * k, 8, b.h - 8 * k, wall->lit );
      rect( img, iw, ih, sx, b.y + 8 * k, 8, 2, wall->shade );
    }
  }
}

void fp_paint( fnd_tower_t const * t, fu8 * img, fi32 iw, fi32 ih, fi32 ox, fi32 with_orb ) {
  if( t->n == 0U ) return;
  fp_box_t base = box_of( t, 0U, ox );
  fi32 tall = floor_h( t ) * (fi32)t->n;
  rect( img, iw, ih, base.x + base.w + base.d, FP_GROUND, tall / 3 + 12, 10, GROUND_SHADE );
  for( fu32 i = 0U; i < t->n; i++ ) {
    fnd_floor_t const * f = &t->f[ i ];
    fp_wall_t const * wall = &WALLS[ f->tex & 3U ];
    fp_box_t b = box_of( t, i, ox );
    rect( img, iw, ih, b.x, b.y, b.w, b.h, wall->lit );
    rect( img, iw, ih, b.x + b.w, b.y, b.d, b.h, wall->shade );
    if( i + 1U < t->n ) {
      fp_box_t a = box_of( t, i + 1U, ox );
      fi32 s = b.h / 3 < 6 ? 6 : b.h / 3;
      fi32 x0 = a.x + 8 > b.x ? a.x + 8 : b.x, x1 = a.x + a.w + a.d + 8 < b.x + b.w ? a.x + a.w + a.d + 8 : b.x + b.w;
      if( x1 > x0 ) rect( img, iw, ih, x0, b.y, x1 - x0, s, wall->shade );
    }
    openings( f, b, wall, img, iw, ih );
  }
  if( !with_orb ) return;
  fp_box_t top = box_of( t, t->n - 1U, ox );
  fi32 r = 18;
  fi32 cx = top.x + top.w + top.d + 28, cy = top.y - 44;
  if( cx + r > ox + FP_W - 4 ) cx = top.x - 28;
  if( cy - r < 12 ) cy = 12 + r;
  disc( img, iw, ih, cx, cy, r, ORBS[ t->accent & 3U ][ 0 ], ORBS[ t->accent & 3U ][ 1 ], 0 );
}
