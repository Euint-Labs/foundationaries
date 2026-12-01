#include "fnd_el.h"

#define EXPORT( name ) __attribute__( ( export_name( name ) ) )
#define TILE 240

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

static fu8 g_tile[ TILE * TILE * 4 ];
static fu8 g_mask[ TILE * TILE ];

EXPORT( "tile_ptr" ) fu8 * tile_ptr( void ) { return g_tile; }
EXPORT( "tile_size" ) fi32 tile_size( void ) { return TILE; }

EXPORT( "tile" ) void tile( fi32 i, fi32 phase ) {
  el_cv_t cv = { g_tile, g_mask, TILE, TILE, 200, phase };
  el_cv_t * c = &cv;
  el_wall_t const * W = EL_WALL;
  if( i == 21 ) cv.ground = 130;
  el_sky( c );
  switch( i ) {
    case 0: el_block( c, 70, 70, 100, 130, 12, &W[ 0 ] ); break;
    case 1: el_terrace( c, 40, 80, 150, 120, 12, 3, &W[ 1 ] ); break;
    case 2: el_block( c, 30, 110, 80, 90, 10, &W[ 2 ] ); el_cantilever( c, 30, 100, 80, 90, 100, &W[ 2 ] ); break;
    case 3: el_colonnade( c, 30, 90, 170, 110, 4, &W[ 0 ] ); break;
    case 4: el_loggia( c, 50, 70, 140, 130, &W[ 4 ] ); break;
    case 5: el_bridge( c, 30, 100, 170, 100, &W[ 1 ] ); break;
    case 6: el_block( c, 120, 80, 90, 120, 12, &W[ 2 ] ); el_stair( c, 30, 80, 90, 120, -1, &W[ 2 ] ); break;
    case 7: el_block( c, 120, 60, 90, 140, 12, &W[ 3 ] ); el_zigzag( c, 40, 60, 80, 140, &W[ 3 ] ); break;
    case 8: el_block( c, 50, 60, 140, 140, 12, &W[ 1 ] ); el_balcony( c, 85, 125, 70, &W[ 1 ] ); el_door( c, 105, 85, 30, 38, &W[ 1 ] ); break;
    case 9: el_block( c, 50, 60, 140, 140, 12, &W[ 0 ] ); el_door( c, 102, 126, 36, 70, &W[ 0 ] ); break;
    case 10: el_block( c, 50, 60, 140, 140, 12, &W[ 2 ] ); el_oculus( c, 120, 115, 24, &W[ 2 ] ); break;
    case 11: el_block( c, 50, 60, 140, 140, 12, &W[ 3 ] ); el_slots( c, 72, 90, 100, 64, &W[ 3 ] ); break;
    case 12: el_block( c, 50, 60, 140, 140, 12, &W[ 4 ] ); el_lattice( c, 82, 90, 78, 66, &W[ 4 ] ); break;
    case 13: el_block( c, 50, 60, 140, 140, 12, &W[ 2 ] ); el_door( c, 102, 140, 36, 56, &W[ 2 ] ); el_awning( c, 88, 118, 64, &W[ 0 ] ); break;
    case 14: el_block( c, 40, 120, 160, 80, 12, &W[ 2 ] ); el_pergola( c, 58, 86, 120, 34, &W[ 2 ] ); break;
    case 15: el_block( c, 60, 120, 120, 80, 12, &W[ 4 ] ); el_dome( c, 120, 120, 48, &W[ 0 ] ); break;
    case 16: el_block( c, 40, 130, 160, 70, 12, &W[ 1 ] ); el_tank( c, 98, 130, 48, 96, &W[ 4 ] ); break;
    case 17: el_block( c, 40, 140, 160, 60, 12, &W[ 3 ] ); el_belvedere( c, 80, 140, 80, 70, &W[ 4 ] ); break;
    case 18: el_block( c, 160, 120, 60, 80, 10, &W[ 2 ] ); el_cypress( c, 70, 200, 150 ); el_cypress( c, 120, 200, 110 ); break;
    case 19: el_block( c, 40, 140, 160, 60, 12, &W[ 1 ] ); el_potted( c, 85, 140, 18 ); el_potted( c, 150, 140, 13 ); break;
    case 20: el_block( c, 70, 70, 110, 130, 12, &W[ 4 ] ); el_door( c, 110, 140, 32, 56, &W[ 4 ] ); el_pool( c, 16, 200 ); break;
    case 21: el_block( c, 60, 40, 110, 90, 10, &W[ 0 ] ); el_foundation( c, 60, 110, 96 ); break;
    case 22: el_sphere( c, 120, 100, 34, 0U ); el_sphere( c, 60, 60, 14, 1U ); el_sphere( c, 185, 150, 18, 2U ); el_sphere( c, 70, 165, 10, 3U ); break;
    default: el_block( c, 50, 60, 140, 140, 12, &W[ 5 ] ); el_slots( c, 70, 80, 100, 40, &W[ 5 ] ); el_door( c, 102, 140, 36, 56, &W[ 5 ] ); break;
  }
  el_finish( c );
}
