#include <thru-sdk/c/tn_sdk.h>
#include <thru-sdk/c/tn_sdk_txn.h>
#include <thru-sdk/c/tn_sdk_syscall.h>
#include <thru-sdk/c/tn_sdk_programs.h>
#include "fnd.h"
#include "fnd_art.h"

static tsdk_program_addr_t const EOA_PROGRAM = { .uc = TSDK_EOA_PROGRAM_ADDR_BYTES };
static tsdk_program_addr_t const PASSKEY_MANAGER = { .uc = {
  0x3c, 0x04, 0x92, 0x22, 0xf8, 0xc8, 0x83, 0x3d, 0xa4, 0x67, 0x50, 0x88, 0x22, 0x1b, 0xdb, 0x4f,
  0x4d, 0x17, 0x57, 0xd5, 0x5e, 0xe6, 0x46, 0x76, 0x23, 0xdb, 0x83, 0x2d, 0xa9, 0xf3, 0x22, 0x06 } };
static tsdk_program_addr_t const TOKEN_PROGRAM = { .uc = TSDK_TOKEN_PROGRAM_ADDR_BYTES };
static tsdk_program_addr_t const WTHRU_PROGRAM = { .uc = {
  0x59, 0x31, 0xd1, 0x51, 0x38, 0x4f, 0x44, 0xae, 0xfd, 0x99, 0x37, 0x83, 0xfb, 0x50, 0x6d, 0xd1,
  0xe3, 0x83, 0x7e, 0xac, 0xe4, 0x90, 0xed, 0xa3, 0x6d, 0x81, 0x3c, 0xbe, 0xf2, 0x27, 0x76, 0x31 } };
static tsdk_program_addr_t const AMM_PROGRAM = { .uc = {
  0x00, 0xc3, 0x31, 0xf2, 0x01, 0xb8, 0xe1, 0x17, 0x0e, 0xc9, 0x1a, 0x8d, 0x61, 0x9e, 0x79, 0xa4,
  0x36, 0x80, 0x26, 0x81, 0x92, 0xd1, 0x1f, 0x24, 0x3d, 0x8c, 0x41, 0x37, 0xde, 0xac, 0x3b, 0xc9 } };
static char const COLLECTION_SEED[] = "foundationaries";
static char const PIECE_SEED[] = "piece";

static void check_rc( ulong rc ) {
  if( rc != TSDK_SUCCESS ) tsdk_revert( rc );
}

static void require_idx( ushort idx ) {
  if( !tsdk_is_account_idx_valid( idx ) ) tsdk_revert( FND_ERR_ACCOUNT_INDEX );
}

static uchar const * address_of( ushort idx ) {
  return (uchar const *)&tsdk_txn_get_acct_addrs( tsdk_get_txn( ) )[ idx ];
}

static int same_key( void const * a, void const * b ) {
  return memcmp( a, b, 32UL ) == 0;
}

static int is_authorized( void const * key ) {
  return tsdk_is_account_authorized_by_pubkey( (tn_pubkey_t const *)key );
}

static ushort index_of( void const * key ) {
  tsdk_txn_t const * txn = tsdk_get_txn( );
  ushort n = tsdk_txn_account_cnt( txn );
  for( ushort i = 0U; i < n; i++ ) if( same_key( address_of( i ), key ) ) return i;
  tsdk_revert( FND_ERR_ACCOUNT_INDEX );
  return 0U;
}

static void emit( ulong type, uint id, uchar floors, void const * who, ulong amount ) {
  fnd_event_t ev;
  memset( &ev, 0, sizeof( ev ) );
  ev.event_type = type; ev.id = id; ev.floors = floors; ev.amount = amount; ev.slot = tsdk_get_current_block_ctx( )->slot;
  if( who ) memcpy( &ev.who, who, 32UL );
  check_rc( tsys_emit_event( (uchar const *)&ev, sizeof( ev ) ) );
}

static fnd_collection_t * load_collection( ushort idx, int writable ) {
  require_idx( idx );
  tsdk_account_meta_t const * meta = tsdk_get_account_meta( idx );
  uchar const * data = tsdk_get_account_data_ptr( idx );
  if( !tsdk_is_account_owned_by_current_program( idx ) ||
      !( tsdk_account_is( data, meta->data_sz, FND_TYPE_COLLECTION, sizeof( fnd_collection_t ) ) ||
         tsdk_account_is( data, meta->data_sz, FND_TYPE_COLLECTION, FND_COLLECTION_V2_SZ ) ||
         tsdk_account_is( data, meta->data_sz, FND_TYPE_COLLECTION, FND_COLLECTION_V0_SZ ) ) ) tsdk_revert( FND_ERR_BAD_COLLECTION );
  if( writable ) check_rc( tsys_set_account_data_writable( idx ) );
  return (fnd_collection_t *)tsdk_get_account_data_ptr( idx );
}

static fnd_piece_t * load_piece( ushort idx, int writable ) {
  require_idx( idx );
  tsdk_account_meta_t const * meta = tsdk_get_account_meta( idx );
  uchar const * data = tsdk_get_account_data_ptr( idx );
  if( !tsdk_is_account_owned_by_current_program( idx ) || !tsdk_account_is_at_least( data, meta->data_sz, FND_TYPE_PIECE, sizeof( fnd_piece_t ) ) ) tsdk_revert( FND_ERR_BAD_PIECE );
  fnd_piece_t const * p = (fnd_piece_t const *)data;
  if( meta->data_sz != sizeof( fnd_piece_t ) + (ulong)p->floors * sizeof( fnd_floor_rec_t ) ) tsdk_revert( FND_ERR_BAD_PIECE );
  if( writable ) check_rc( tsys_set_account_data_writable( idx ) );
  return (fnd_piece_t *)tsdk_get_account_data_ptr( idx );
}

static int has_fnd( ushort idx, fnd_collection_t const * c ) {
  static uchar const zero[ 32 ] = { 0 };
  return tsdk_get_account_meta( idx )->data_sz >= sizeof( fnd_collection_t ) && memcmp( &c->fnd_mint, zero, 32UL ) != 0;
}

static fnd_growth_t const * growth_of( ushort idx ) {
  if( tsdk_get_account_meta( idx )->data_sz != FND_COLLECTION_V2_SZ ) return NULL;
  fnd_growth_t const * g = (fnd_growth_t const *)( (uchar const *)tsdk_get_account_data_ptr( idx ) + sizeof( fnd_collection_t ) );
  return g->holder_mult ? g : NULL;
}

static void invoke( void const * payload, ulong sz, ushort program_idx, ushort signer_idx ) {
  uchar auth[ 16 ] __attribute__((aligned( 8 )));
  ulong magic = TSDK_INVOKE_AUTH_MAGIC;
  ushort counts[ 3 ] = { 1U, 0U, signer_idx };
  memcpy( auth, &magic, 8UL );
  memcpy( auth + 8, counts, 6UL );
  ulong err = 0UL;
  check_rc( tsys_invoke( payload, sz, program_idx, signer_idx == 0xFFFFU ? NULL : (tsdk_invoke_auth_t const *)auth, &err ) );
  check_rc( err );
}

static ulong token_amount( ushort idx ) {
  ulong v;
  memcpy( &v, (uchar const *)tsdk_get_account_data_ptr( idx ) + 65, sizeof( ulong ) );
  return v;
}

static void require_program( ushort idx, tsdk_program_addr_t const * p ) {
  require_idx( idx );
  if( !tsdk_is_program_at_idx( idx, p ) ) tsdk_revert( FND_ERR_BAD_ACCOUNT );
}

static void require_key( ushort idx, void const * key ) {
  require_idx( idx );
  if( !same_key( address_of( idx ), key ) ) tsdk_revert( FND_ERR_BAD_ACCOUNT );
}

static void require_params( fnd_params_t const * p ) {
  if( (ulong)p->dev_bps + p->foundation_bps + p->liquidity_bps != FND_BPS || p->demolish_bps > FND_BPS ||
      p->max_floors == 0U || p->max_floors > FND_FLOOR_CAP || p->edition == 0U ) tsdk_revert( FND_ERR_BAD_PARAMS );
}

static uchar const * passkey_signature( ushort signer_idx ) {
  ushort caller = tsdk_get_caller_program_acc_idx( );
  if( caller == TSDK_CALLER_PROGRAM_NONE || !tsdk_is_program_at_idx( caller, &PASSKEY_MANAGER ) ) tsdk_revert( FND_ERR_NOT_PASSKEY );
  tsdk_txn_t const * txn = tsdk_get_txn( );
  uchar const * top = tsdk_txn_get_instr_data( txn );
  if( tsdk_txn_get_instr_data_sz( txn ) < 72U || top[ 0 ] != 1U ) tsdk_revert( FND_ERR_NOT_PASSKEY );
  ushort wallet, adl;
  memcpy( &wallet, top + 1, sizeof( ushort ) );
  memcpy( &adl, top + 68, sizeof( ushort ) );
  if( wallet != signer_idx || adl == 0U ) tsdk_revert( FND_ERR_NOT_PASSKEY );
  uchar any = 0U;
  for( ulong i = 0UL; i < 64UL; i++ ) any |= top[ 4 + i ];
  if( !any ) tsdk_revert( FND_ERR_NOT_PASSKEY );
  return top + 4;
}

static void pay( ushort from_idx, ushort to_idx, ulong amount ) {
  if( !amount ) return;
  tn_pubkey_t const * owner = &tsdk_get_account_meta( from_idx )->owner;
  ushort via = index_of( owner );
  ulong err = 0UL;
  if( tsdk_is_program_at_idx( via, &PASSKEY_MANAGER ) ) {
    fnd_pm_transfer_t p;
    p.tag = 2U; p.wallet_idx = from_idx; p.to_idx = to_idx; p.amount = amount;
    check_rc( tsys_invoke( &p, sizeof( p ), via, NULL, &err ) );
  } else if( tsdk_is_program_at_idx( via, &EOA_PROGRAM ) ) {
    fnd_eoa_transfer_t p;
    p.instruction_type = 1U; p.amount = amount; p.from_idx = from_idx; p.to_idx = to_idx;
    check_rc( tsys_invoke( &p, sizeof( p ), via, NULL, &err ) );
  } else tsdk_revert( FND_ERR_BAD_PAYER );
  check_rc( err );
}

static ulong part( ulong amount, ushort bps ) {
  return ( amount / FND_BPS ) * bps + ( ( amount % FND_BPS ) * bps ) / FND_BPS;
}

static void receive_native( ushort idx ) {
  tsdk_account_meta_t const * meta = tsdk_get_account_meta( idx );
  check_rc( tsys_account_set_flags( idx, (uchar)( meta->flags | TSDK_ACCOUNT_FLAG_RECEIVE_NATIVE ) ) );
}

static void settle_floor( fnd_piece_t * p, uchar const * sig, tn_pubkey_t const * signer ) {
  fnd_tower_t g_tower;
  fnd_reset( &g_tower );
  for( uchar i = 0U; i < p->floors; i++ ) {
    fnd_floor_t * f = &g_tower.f[ i ];
    f->x = p->floor[ i ].x; f->w = p->floor[ i ].w; f->dx = p->floor[ i ].dx; f->tex = 0U; f->lights = 0U;
  }
  g_tower.n = p->floors;
  tsdk_block_ctx_t const * blk = tsdk_get_current_block_ctx( );
  fnd_add( &g_tower, sig, (fu8 const *)&blk->block_producer );
  fnd_floor_rec_t * rec = &p->floor[ p->floors ];
  memset( rec, 0, sizeof( fnd_floor_rec_t ) );
  memcpy( &rec->signer, signer, 32UL );
  memcpy( rec->sig, sig, 64UL );
  memcpy( &rec->producer, &blk->block_producer, 32UL );
  memcpy( &rec->hash, &blk->cur_block_hash, 32UL );
  rec->block_time = blk->block_time;
  p->floors = (uchar)( p->floors + 1U );
  for( uchar i = 0U; i < p->floors; i++ ) {
    p->floor[ i ].x = (signed char)g_tower.f[ i ].x;
    p->floor[ i ].w = (uchar)g_tower.f[ i ].w;
    p->floor[ i ].dx = (signed char)g_tower.f[ i ].dx;
  }
}

static void grow( ushort idx, uchar floors ) {
  check_rc( tsys_account_resize( idx, sizeof( fnd_piece_t ) + (ulong)floors * sizeof( fnd_floor_rec_t ) ) );
}

static void handle_init( uchar const * instr, ulong sz ) {
  if( sz < sizeof( fnd_init_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_init_args_t const * a = (fnd_init_args_t const *)instr;
  if( sz != sizeof( fnd_init_args_t ) + a->proof_size ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_params_t params = a->params;
  require_params( &params );
  require_idx( a->collection_idx );
  uchar seed[ TN_SEED_SIZE ];
  memset( seed, 0, TN_SEED_SIZE );
  memcpy( seed, COLLECTION_SEED, sizeof( COLLECTION_SEED ) - 1UL );
  check_rc( tsys_account_create( a->collection_idx, seed, instr + sizeof( fnd_init_args_t ), a->proof_size ) );
  check_rc( tsys_set_account_data_writable( a->collection_idx ) );
  check_rc( tsys_account_resize( a->collection_idx, sizeof( fnd_collection_t ) ) );
  receive_native( a->collection_idx );
  fnd_collection_t * c = (fnd_collection_t *)tsdk_get_account_data_ptr( a->collection_idx );
  memset( c, 0, sizeof( fnd_collection_t ) );
  c->account_type = FND_TYPE_COLLECTION;
  c->params = params;
  memcpy( &c->authority, address_of( 0U ), 32UL );
  memcpy( &c->dev, a->dev, 32UL );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_mint( uchar const * instr, ulong sz ) {
  if( sz < sizeof( fnd_mint_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_mint_args_t const * a = (fnd_mint_args_t const *)instr;
  if( sz != sizeof( fnd_mint_args_t ) + a->proof_size ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_collection_t * c = load_collection( a->collection_idx, 1 );
  if( c->paused ) tsdk_revert( FND_ERR_PAUSED );
  if( c->minted >= c->params.edition ) tsdk_revert( FND_ERR_SOLD_OUT );
  require_idx( a->payer_idx );
  require_idx( a->dev_idx );
  if( !same_key( address_of( a->dev_idx ), &c->dev ) ) tsdk_revert( FND_ERR_BAD_DEV );
  uchar const * sig = passkey_signature( a->payer_idx );
  if( !tsdk_is_account_authorized_by_idx( a->payer_idx ) ) tsdk_revert( FND_ERR_NOT_OWNER );

  require_idx( a->piece_idx );
  uint id = c->minted + 1U;
  uchar seed[ TN_SEED_SIZE ];
  memset( seed, 0, TN_SEED_SIZE );
  memcpy( seed, PIECE_SEED, sizeof( PIECE_SEED ) - 1UL );
  memcpy( seed + 8, &id, sizeof( uint ) );
  check_rc( tsys_account_create( a->piece_idx, seed, instr + sizeof( fnd_mint_args_t ), a->proof_size ) );
  check_rc( tsys_set_account_data_writable( a->piece_idx ) );
  grow( a->piece_idx, 1U );
  receive_native( a->piece_idx );

  ulong price = c->params.price, to_dev = part( price, c->params.dev_bps ), to_piece = part( price, c->params.foundation_bps );
  ulong to_pool = price - to_dev - to_piece;
  pay( a->payer_idx, a->dev_idx, to_dev );
  pay( a->payer_idx, a->piece_idx, to_piece );
  pay( a->payer_idx, a->collection_idx, to_pool );
  c->liquidity_pending += to_pool;
  c->minted = id;
  if( has_fnd( a->collection_idx, c ) ) {
    ulong left = c->fnd_supply - c->fnd_released - c->fnd_pending;
    c->fnd_pending += c->fnd_per_mint < left ? c->fnd_per_mint : left;
  }

  fnd_piece_t * p = (fnd_piece_t *)tsdk_get_account_data_ptr( a->piece_idx );
  memset( p, 0, sizeof( fnd_piece_t ) );
  p->account_type = FND_TYPE_PIECE;
  p->state = FND_STATE_LIVE;
  p->id = id;
  memcpy( &p->owner, address_of( a->payer_idx ), 32UL );
  p->minted_slot = tsdk_get_current_block_ctx( )->slot;
  settle_floor( p, sig, (tn_pubkey_t const *)address_of( a->payer_idx ) );
  emit( FND_EVENT_MINTED, id, p->floors, &p->owner, price );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_transfer( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_transfer_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_transfer_args_t const * a = (fnd_transfer_args_t const *)instr;
  load_collection( a->collection_idx, 0 );
  fnd_piece_t * p = load_piece( a->piece_idx, 1 );
  if( p->state != FND_STATE_LIVE ) tsdk_revert( FND_ERR_DEMOLISHED );
  if( !is_authorized( &p->owner ) ) tsdk_revert( FND_ERR_NOT_OWNER );
  memcpy( &p->owner, a->new_owner, 32UL );
  p->signable = 1U;
  emit( FND_EVENT_TRANSFER, p->id, p->floors, a->new_owner, 0UL );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_sign( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_sign_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_sign_args_t const * a = (fnd_sign_args_t const *)instr;
  fnd_collection_t const * c = load_collection( a->collection_idx, 0 );
  if( c->paused ) tsdk_revert( FND_ERR_PAUSED );
  fnd_piece_t * p = load_piece( a->piece_idx, 1 );
  if( p->state != FND_STATE_LIVE ) tsdk_revert( FND_ERR_DEMOLISHED );
  require_idx( a->signer_idx );
  uchar const * sig = passkey_signature( a->signer_idx );
  uchar const * signer = address_of( a->signer_idx );
  if( !tsdk_is_account_authorized_by_idx( a->signer_idx ) ) tsdk_revert( FND_ERR_NOT_OWNER );
  if( p->floors >= c->params.max_floors ) tsdk_revert( FND_ERR_MAX_FLOORS );
  int holder = same_key( signer, &p->owner );
  int last = -1;
  for( uchar i = 0U; i < p->floors; i++ ) if( same_key( &p->floor[ i ].signer, signer ) ) last = (int)i;
  fnd_growth_t const * g = growth_of( a->collection_idx );
  ulong mult = 1UL, fee = 0UL;
  if( !g ) {
    if( !holder ) tsdk_revert( FND_ERR_NOT_OWNER );
    if( !( p->signable & 1U ) ) tsdk_revert( FND_ERR_NOT_SIGNABLE );
    if( last >= 0 ) tsdk_revert( FND_ERR_ALREADY_SIGNED );
  } else if( holder ) {
    if( last >= 0 ) {
      if( tsdk_get_current_block_ctx( )->block_time < p->floor[ last ].block_time + g->cooldown_ns ) tsdk_revert( FND_ERR_COOLDOWN );
      mult = g->holder_mult;
    }
  } else {
    if( p->signable & FND_GUESTS_CLOSED ) tsdk_revert( FND_ERR_GUESTS_CLOSED );
    if( last >= 0 ) tsdk_revert( FND_ERR_ALREADY_SIGNED );
    fee = g->guest_fee;
  }
  uchar n = p->floors;
  if( has_fnd( a->collection_idx, c ) ) {
    ulong burn = ( c->params.burn_base + c->params.burn_step * (ulong)n ) * mult;
    require_idx( a->signer_fnd_idx );
    fnd_token_op_t op;
    op.tag = 4U; op.a_idx = a->signer_fnd_idx; op.b_idx = index_of( &c->fnd_mint ); op.authority_idx = a->signer_idx; op.amount = burn;
    invoke( &op, sizeof( op ), index_of( TOKEN_PROGRAM.uc ), 0xFFFFU );
  }
  if( fee ) pay( a->signer_idx, a->piece_idx, fee );
  grow( a->piece_idx, (uchar)( n + 1U ) );
  p = (fnd_piece_t *)tsdk_get_account_data_ptr( a->piece_idx );
  settle_floor( p, sig, (tn_pubkey_t const *)signer );
  p->signable = (uchar)( p->signable & FND_GUESTS_CLOSED );
  emit( FND_EVENT_SIGNED, p->id, p->floors, signer, fee );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_set_growth( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_set_growth_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_set_growth_args_t const * a = (fnd_set_growth_args_t const *)instr;
  fnd_collection_t * c = load_collection( a->collection_idx, 1 );
  if( !is_authorized( &c->authority ) ) tsdk_revert( FND_ERR_NOT_AUTHORITY );
  ulong had = tsdk_get_account_meta( a->collection_idx )->data_sz;
  if( had < FND_COLLECTION_V2_SZ ) {
    check_rc( tsys_account_resize( a->collection_idx, FND_COLLECTION_V2_SZ ) );
    memset( (uchar *)tsdk_get_account_data_ptr( a->collection_idx ) + had, 0, FND_COLLECTION_V2_SZ - had );
  }
  fnd_growth_t * g = (fnd_growth_t *)( (uchar *)tsdk_get_account_data_ptr( a->collection_idx ) + sizeof( fnd_collection_t ) );
  g->holder_mult = a->holder_mult;
  g->cooldown_ns = a->cooldown_ns;
  g->guest_fee = a->guest_fee;
  tsdk_return( TSDK_SUCCESS );
}

static void handle_set_guests( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_set_guests_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_set_guests_args_t const * a = (fnd_set_guests_args_t const *)instr;
  load_collection( a->collection_idx, 0 );
  fnd_piece_t * p = load_piece( a->piece_idx, 1 );
  if( p->state != FND_STATE_LIVE ) tsdk_revert( FND_ERR_DEMOLISHED );
  if( !is_authorized( &p->owner ) ) tsdk_revert( FND_ERR_NOT_OWNER );
  p->signable = a->closed ? (uchar)( p->signable | FND_GUESTS_CLOSED ) : (uchar)( p->signable & (uchar)~FND_GUESTS_CLOSED );
  emit( FND_EVENT_GUESTS, p->id, p->floors, &p->owner, a->closed ? 1UL : 0UL );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_foundation( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_foundation_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_foundation_args_t const * a = (fnd_foundation_args_t const *)instr;
  load_collection( a->collection_idx, 0 );
  fnd_piece_t const * p = load_piece( a->piece_idx, 0 );
  if( p->state != FND_STATE_LIVE ) tsdk_revert( FND_ERR_DEMOLISHED );
  if( !a->amount ) tsdk_revert( FND_ERR_NOTHING );
  require_idx( a->payer_idx );
  if( !tsdk_is_account_authorized_by_idx( a->payer_idx ) ) tsdk_revert( FND_ERR_BAD_PAYER );
  pay( a->payer_idx, a->piece_idx, a->amount );
  emit( FND_EVENT_FOUNDATION, p->id, p->floors, address_of( a->payer_idx ), a->amount );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_demolish( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_demolish_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_demolish_args_t const * a = (fnd_demolish_args_t const *)instr;
  fnd_collection_t const * c = load_collection( a->collection_idx, 0 );
  fnd_piece_t * p = load_piece( a->piece_idx, 1 );
  if( p->state != FND_STATE_LIVE ) tsdk_revert( FND_ERR_DEMOLISHED );
  if( !is_authorized( &p->owner ) ) tsdk_revert( FND_ERR_NOT_OWNER );
  require_idx( a->owner_idx );
  require_idx( a->dev_idx );
  if( !same_key( address_of( a->owner_idx ), &p->owner ) ) tsdk_revert( FND_ERR_NOT_OWNER );
  if( !same_key( address_of( a->dev_idx ), &c->dev ) ) tsdk_revert( FND_ERR_BAD_DEV );
  ulong held = tsdk_get_account_meta( a->piece_idx )->balance;
  ulong fee = part( held, c->params.demolish_bps );
  if( fee ) check_rc( tsys_account_transfer( a->piece_idx, a->dev_idx, fee ) );
  if( held - fee ) check_rc( tsys_account_transfer( a->piece_idx, a->owner_idx, held - fee ) );
  p->state = FND_STATE_DEMOLISHED;
  p->signable = 0U;
  emit( FND_EVENT_DEMOLISHED, p->id, p->floors, &p->owner, held - fee );
  memset( &p->owner, 0, 32UL );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_set_params( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_set_params_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_set_params_args_t const * a = (fnd_set_params_args_t const *)instr;
  fnd_collection_t * c = load_collection( a->collection_idx, 1 );
  if( !is_authorized( &c->authority ) ) tsdk_revert( FND_ERR_NOT_AUTHORITY );
  fnd_params_t params = a->params;
  require_params( &params );
  if( params.edition < c->minted ) tsdk_revert( FND_ERR_BAD_PARAMS );
  c->params = params;
  tsdk_return( TSDK_SUCCESS );
}

static void handle_set_paused( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_set_paused_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_set_paused_args_t const * a = (fnd_set_paused_args_t const *)instr;
  fnd_collection_t * c = load_collection( a->collection_idx, 1 );
  if( !is_authorized( &c->authority ) ) tsdk_revert( FND_ERR_NOT_AUTHORITY );
  c->paused = a->paused ? (uchar)1U : (uchar)0U;
  tsdk_return( TSDK_SUCCESS );
}

static void handle_set_fnd( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_set_fnd_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_set_fnd_args_t const * a = (fnd_set_fnd_args_t const *)instr;
  fnd_collection_t * c = load_collection( a->collection_idx, 1 );
  if( !is_authorized( &c->authority ) ) tsdk_revert( FND_ERR_NOT_AUTHORITY );
  ulong had = tsdk_get_account_meta( a->collection_idx )->data_sz;
  if( had < sizeof( fnd_collection_t ) ) {
    check_rc( tsys_account_resize( a->collection_idx, sizeof( fnd_collection_t ) ) );
    c = (fnd_collection_t *)tsdk_get_account_data_ptr( a->collection_idx );
    memset( (uchar *)c + had, 0, sizeof( fnd_collection_t ) - had );
  }
  if( !a->fnd_supply || a->fnd_per_mint > a->fnd_supply || c->fnd_released ) tsdk_revert( FND_ERR_BAD_PARAMS );
  memcpy( &c->fnd_mint, a->fnd_mint, 32UL );
  memcpy( &c->fnd_reserve, a->fnd_reserve, 32UL );
  memcpy( &c->wthru_reserve, a->wthru_reserve, 32UL );
  memcpy( &c->lp_reserve, a->lp_reserve, 32UL );
  memcpy( &c->pool, a->pool, 32UL );
  c->fnd_per_mint = a->fnd_per_mint;
  c->fnd_supply = a->fnd_supply;
  tsdk_return( TSDK_SUCCESS );
}

static void handle_stage( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_stage_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_stage_args_t const * a = (fnd_stage_args_t const *)instr;
  fnd_collection_t * c = load_collection( a->collection_idx, 1 );
  if( !has_fnd( a->collection_idx, c ) ) tsdk_revert( FND_ERR_NO_FND );
  require_program( a->wthru_program_idx, &WTHRU_PROGRAM );
  require_program( a->token_program_idx, &TOKEN_PROGRAM );
  require_key( a->pool_idx, &c->pool );
  uchar const * pool = tsdk_get_account_data_ptr( a->pool_idx );
  require_key( a->vault_one_idx, pool + 108 );
  require_key( a->vault_two_idx, pool + 140 );
  int fnd_one = same_key( pool + 44, &c->fnd_mint );
  ulong rf = token_amount( fnd_one ? a->vault_one_idx : a->vault_two_idx );
  ulong rw = token_amount( fnd_one ? a->vault_two_idx : a->vault_one_idx );
  require_key( a->fnd_mint_idx, &c->fnd_mint );
  require_key( a->fnd_reserve_idx, &c->fnd_reserve );
  require_key( a->wthru_reserve_idx, &c->wthru_reserve );
  require_idx( a->wthru_vault_idx );
  require_idx( a->wthru_mint_idx );
  uchar const * vault = tsdk_get_account_data_ptr( a->wthru_vault_idx );
  if( !same_key( &tsdk_get_account_meta( a->wthru_vault_idx )->owner, WTHRU_PROGRAM.uc ) ||
      !same_key( vault + 1, address_of( a->wthru_mint_idx ) ) ) tsdk_revert( FND_ERR_BAD_ACCOUNT );
  ulong last;
  memcpy( &last, vault + 33, sizeof( ulong ) );
  if( tsdk_get_account_meta( a->wthru_vault_idx )->balance != last ) tsdk_revert( FND_ERR_VAULT_DIRTY );

  ulong pend_thru = c->liquidity_pending, pend_fnd = c->fnd_pending;
  ulong have_fnd = token_amount( a->fnd_reserve_idx ), have_thru = token_amount( a->wthru_reserve_idx );
  ulong thru = pend_thru, fnd = pend_fnd;
  if( rf && rw ) {
    ulong need = (ulong)( (__uint128_t)( pend_thru + have_thru ) * rf / rw );
    if( need <= have_fnd ) fnd = 0UL;
    else if( need - have_fnd <= pend_fnd ) fnd = need - have_fnd;
    else {
      ulong match = (ulong)( (__uint128_t)( have_fnd + pend_fnd ) * rw / rf );
      thru = match <= have_thru ? 0UL : ( match - have_thru < pend_thru ? match - have_thru : pend_thru );
    }
  }
  if( !thru && !fnd ) tsdk_revert( FND_ERR_NOTHING );

  if( thru ) {
    check_rc( tsys_account_transfer( a->collection_idx, a->wthru_vault_idx, thru ) );
    fnd_wthru_deposit_t dep;
    dep.tag = 1U; dep.token_program_idx = a->token_program_idx; dep.vault_idx = a->wthru_vault_idx; dep.mint_idx = a->wthru_mint_idx; dep.dest_idx = a->wthru_reserve_idx;
    invoke( &dep, sizeof( dep ), a->wthru_program_idx, 0xFFFFU );
  }
  if( fnd ) {
    fnd_token_op_t mint;
    mint.tag = 3U; mint.a_idx = a->fnd_mint_idx; mint.b_idx = a->fnd_reserve_idx; mint.authority_idx = a->collection_idx; mint.amount = fnd;
    invoke( &mint, sizeof( mint ), a->token_program_idx, a->collection_idx );
  }

  c = (fnd_collection_t *)tsdk_get_account_data_ptr( a->collection_idx );
  c->fnd_released += fnd;
  c->fnd_pending -= fnd;
  c->liquidity_pending -= thru;
  emit( FND_EVENT_STAGED, 0U, 0U, address_of( a->collection_idx ), thru );
  tsdk_return( TSDK_SUCCESS );
}

static void handle_pool( uchar const * instr, ulong sz ) {
  if( sz != sizeof( fnd_pool_args_t ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  fnd_pool_args_t const * a = (fnd_pool_args_t const *)instr;
  fnd_collection_t * c = load_collection( a->collection_idx, 0 );
  if( !has_fnd( a->collection_idx, c ) ) tsdk_revert( FND_ERR_NO_FND );
  require_program( a->amm_program_idx, &AMM_PROGRAM );
  require_program( a->token_program_idx, &TOKEN_PROGRAM );
  require_key( a->fnd_reserve_idx, &c->fnd_reserve );
  require_key( a->wthru_reserve_idx, &c->wthru_reserve );
  require_key( a->lp_reserve_idx, &c->lp_reserve );
  require_key( a->pool_idx, &c->pool );
  require_idx( a->vault_one_idx );
  require_idx( a->vault_two_idx );
  require_idx( a->lp_mint_idx );
  if( !token_amount( a->fnd_reserve_idx ) || !token_amount( a->wthru_reserve_idx ) ) tsdk_revert( FND_ERR_NOTHING );

  uchar const * wthru_mint = (uchar const *)tsdk_get_account_data_ptr( a->wthru_reserve_idx ) + 1;
  int fnd_first = memcmp( &c->fnd_mint, wthru_mint, 32UL ) < 0;
  fnd_amm_add_t add;
  add.tag = 1U; add.pool_idx = a->pool_idx; add.depositor_idx = a->collection_idx;
  add.one_idx = fnd_first ? a->fnd_reserve_idx : a->wthru_reserve_idx;
  add.two_idx = fnd_first ? a->wthru_reserve_idx : a->fnd_reserve_idx;
  add.lp_idx = a->lp_reserve_idx; add.vault_one_idx = a->vault_one_idx; add.vault_two_idx = a->vault_two_idx;
  add.lp_mint_idx = a->lp_mint_idx; add.token_program_idx = a->token_program_idx;
  add.max_one = token_amount( add.one_idx ); add.max_two = token_amount( add.two_idx ); add.min_lp = 0UL;
  ulong lp_before = token_amount( a->lp_reserve_idx );
  invoke( &add, sizeof( add ), a->amm_program_idx, a->collection_idx );
  emit( FND_EVENT_POOLED, 0U, 0U, address_of( a->collection_idx ), token_amount( a->lp_reserve_idx ) - lp_before );
  tsdk_return( TSDK_SUCCESS );
}

TSDK_ENTRYPOINT_FN void start( uchar const * instr, ulong sz ) {
  if( sz < sizeof( uint ) ) tsdk_revert( FND_ERR_INSTR_SIZE );
  uint tag;
  memcpy( &tag, instr, sizeof( uint ) );
  switch( tag ) {
    case FND_IX_INIT:       handle_init( instr, sz );       break;
    case FND_IX_MINT:       handle_mint( instr, sz );       break;
    case FND_IX_TRANSFER:   handle_transfer( instr, sz );   break;
    case FND_IX_SIGN:       handle_sign( instr, sz );       break;
    case FND_IX_FOUNDATION: handle_foundation( instr, sz ); break;
    case FND_IX_DEMOLISH:   handle_demolish( instr, sz );   break;
    case FND_IX_SET_PARAMS: handle_set_params( instr, sz ); break;
    case FND_IX_SET_PAUSED: handle_set_paused( instr, sz ); break;
    case FND_IX_SET_FND:    handle_set_fnd( instr, sz );    break;
    case FND_IX_STAGE:      handle_stage( instr, sz );      break;
    case FND_IX_POOL:       handle_pool( instr, sz );       break;
    case FND_IX_SET_GROWTH: handle_set_growth( instr, sz ); break;
    case FND_IX_SET_GUESTS: handle_set_guests( instr, sz ); break;
    default: tsdk_revert( FND_ERR_INSTR_TAG );
  }
  tsdk_revert( FND_ERR_INSTR_TAG );
}
