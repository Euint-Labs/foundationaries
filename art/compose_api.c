#include "fnd_compose.h"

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

static fc_piece_t g_piece;
static fu8 g_img[ FC_W * FC_H_MAX * 4 ];
static fu8 g_mask[ FC_W * FC_H_MAX ];
static fi32 g_h = FC_H;
static fu8 g_frame[ FC_W * FC_H * 4 ];

EXPORT( "frame_ptr" )      fu8 * frame_ptr( void )             { return g_frame; }
EXPORT( "frame" )          void frame( void )                  { fc_frame( g_img, g_h, g_frame ); }
EXPORT( "img_ptr" )        fu8 * img_ptr( void )               { return g_img; }
EXPORT( "img_w" )          fi32 img_w( void )                  { return FC_W; }
EXPORT( "img_h" )          fi32 img_h( void )                  { return g_h; }
EXPORT( "floor_ptr" )      fu8 * floor_ptr( fu32 i )           { return (fu8 *)&g_piece.f[ i < FND_MAX_FLOORS ? i : 0U ]; }
EXPORT( "floor_size" )     fu32 floor_size( void )             { return (fu32)sizeof( fc_floor_t ); }
EXPORT( "set_count" )      void set_count( fu32 n )            { g_piece.n = n < FND_MAX_FLOORS ? n : FND_MAX_FLOORS; }
EXPORT( "set_foundation" ) void set_foundation( fu32 v )       { g_piece.foundation = v; }
EXPORT( "settle" )         void settle( void )                 { fc_settle( &g_piece ); }
EXPORT( "phase_of" )       fi32 phase_of( fu32 hour )          { return fc_phase( hour ); }
EXPORT( "render_at" ) void render_at( fi32 phase ) {
  g_h = fc_height( &g_piece );
  el_cv_t cv = { g_img, g_mask, FC_W, g_h, g_h - 150, EL_DAY };
  fc_render( &g_piece, &cv, phase, 1 );
}
EXPORT( "render" ) void render( void ) {
  g_h = fc_height( &g_piece );
  el_cv_t cv = { g_img, g_mask, FC_W, g_h, g_h - 150, EL_DAY };
  fc_render( &g_piece, &cv, -1, 1 );
}
