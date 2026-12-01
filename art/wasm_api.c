#include "fnd_paint.h"

#define EXPORT( name ) __attribute__( ( export_name( name ) ) )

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

static fnd_tower_t g_tower;
static fu8 g_px[ FND_W * FND_H ];
static fu8 g_assertion[ 64 ];
static fu8 g_producer[ 32 ];

EXPORT( "px_ptr" )        fu8 * px_ptr( void )        { return g_px; }
EXPORT( "assertion_ptr" ) fu8 * assertion_ptr( void ) { return g_assertion; }
EXPORT( "producer_ptr" )  fu8 * producer_ptr( void )  { return g_producer; }
EXPORT( "reset" )         void reset( void )          { fnd_reset( &g_tower ); }
EXPORT( "add" )           void add( void )            { fnd_add( &g_tower, g_assertion, g_producer ); }
EXPORT( "render" )        void render( void )         { fnd_render( &g_tower, g_px ); }
EXPORT( "floors" )        fu32 floors( void )         { return g_tower.n; }
EXPORT( "lean" )          fi32 lean( void )           { return fnd_lean( &g_tower ); }
EXPORT( "accent" )        fu32 accent( void )         { return g_tower.accent; }
EXPORT( "tex_of" )        fu32 tex_of( fu32 i )       { return i < g_tower.n ? g_tower.f[ i ].tex : 0U; }

#define SKY_MAX_W 12000

static fu8 g_piece[ FP_W * FP_H * 4 ];
static fu8 g_sky[ SKY_MAX_W * FP_H * 4 ];
static fi32 g_sky_w;
static fi32 g_lo, g_hi;

EXPORT( "piece_ptr" )   fu8 * piece_ptr( void )   { return g_piece; }
EXPORT( "sky_ptr" )     fu8 * sky_ptr( void )     { return g_sky; }
EXPORT( "paint_piece" ) void paint_piece( void ) { fp_sky( g_piece, FP_W, FP_H ); fp_paint( &g_tower, g_piece, FP_W, FP_H, 0, 1 ); }
EXPORT( "bounds" )      void bounds( void )      { fp_bounds( &g_tower, &g_lo, &g_hi ); }
EXPORT( "lo" )          fi32 lo( void )          { return g_lo; }
EXPORT( "hi" )          fi32 hi( void )          { return g_hi; }
EXPORT( "sky_begin" )   fi32 sky_begin( fi32 w ) { g_sky_w = w > SKY_MAX_W ? SKY_MAX_W : w; fp_sky( g_sky, g_sky_w, FP_H ); return g_sky_w; }
EXPORT( "sky_add" )     void sky_add( fi32 ox )  { fp_paint( &g_tower, g_sky, g_sky_w, FP_H, ox, 0 ); }
