#ifndef FOUNDATIONARIES_FND_H
#define FOUNDATIONARIES_FND_H

#include <thru-sdk/c/tn_sdk.h>

#define FND_ERR_INSTR_SIZE     (0x5000UL)
#define FND_ERR_INSTR_TAG      (0x5001UL)
#define FND_ERR_ACCOUNT_INDEX  (0x5002UL)
#define FND_ERR_BAD_COLLECTION (0x5003UL)
#define FND_ERR_BAD_PIECE      (0x5004UL)
#define FND_ERR_NOT_AUTHORITY  (0x5005UL)
#define FND_ERR_NOT_OWNER      (0x5006UL)
#define FND_ERR_PAUSED         (0x5007UL)
#define FND_ERR_SOLD_OUT       (0x5008UL)
#define FND_ERR_BAD_DEV        (0x5009UL)
#define FND_ERR_NOT_PASSKEY    (0x500AUL)
#define FND_ERR_NOT_SIGNABLE   (0x500BUL)
#define FND_ERR_ALREADY_SIGNED (0x500CUL)
#define FND_ERR_MAX_FLOORS     (0x500DUL)
#define FND_ERR_BAD_PARAMS     (0x500EUL)
#define FND_ERR_BAD_PAYER      (0x500FUL)
#define FND_ERR_DEMOLISHED     (0x5010UL)
#define FND_ERR_NOTHING        (0x5011UL)
#define FND_ERR_NO_FND         (0x5012UL)
#define FND_ERR_VAULT_DIRTY    (0x5013UL)
#define FND_ERR_BAD_ACCOUNT    (0x5014UL)
#define FND_ERR_COOLDOWN       (0x5015UL)
#define FND_ERR_GUESTS_CLOSED  (0x5016UL)

#define FND_IX_INIT       (0U)
#define FND_IX_MINT       (1U)
#define FND_IX_TRANSFER   (2U)
#define FND_IX_SIGN       (3U)
#define FND_IX_FOUNDATION (4U)
#define FND_IX_DEMOLISH   (5U)
#define FND_IX_SET_PARAMS (6U)
#define FND_IX_SET_PAUSED (7U)
#define FND_IX_SET_FND    (8U)
#define FND_IX_STAGE      (9U)
#define FND_IX_POOL       (10U)
#define FND_IX_SET_GROWTH (11U)
#define FND_IX_SET_GUESTS (12U)

#define FND_TYPE_COLLECTION ((uchar)1)
#define FND_TYPE_PIECE      ((uchar)2)

#define FND_STATE_LIVE       ((uchar)1)
#define FND_STATE_DEMOLISHED ((uchar)2)

#define FND_EVENT_MINTED     (1UL)
#define FND_EVENT_SIGNED     (2UL)
#define FND_EVENT_TRANSFER   (3UL)
#define FND_EVENT_FOUNDATION (4UL)
#define FND_EVENT_DEMOLISHED (5UL)
#define FND_EVENT_STAGED     (6UL)
#define FND_EVENT_POOLED     (7UL)
#define FND_EVENT_GUESTS     (8UL)

#define FND_GUESTS_CLOSED ((uchar)2)

#define FND_BPS (10000UL)
#define FND_FLOOR_CAP 64U

typedef struct __attribute__((packed)) {
  ulong  price;
  uint   edition;
  ushort max_floors;
  ushort dev_bps;
  ushort foundation_bps;
  ushort liquidity_bps;
  ushort demolish_bps;
  ushort reserved;
  ulong  burn_base;
  ulong  burn_step;
} fnd_params_t;

typedef struct __attribute__((packed)) {
  uchar        account_type;
  uchar        paused;
  ushort       reserved;
  uint         minted;
  ulong        liquidity_pending;
  fnd_params_t params;
  tn_pubkey_t  authority;
  tn_pubkey_t  dev;
  tn_pubkey_t  fnd_mint;
  ulong        fnd_per_mint;
  ulong        fnd_supply;
  ulong        fnd_released;
  ulong        fnd_pending;
  tn_pubkey_t  fnd_reserve;
  tn_pubkey_t  wthru_reserve;
  tn_pubkey_t  lp_reserve;
  tn_pubkey_t  pool;
} fnd_collection_t;

#define FND_COLLECTION_V0_SZ (152UL)

typedef struct __attribute__((packed)) {
  ulong  cooldown_ns;
  ulong  guest_fee;
  ushort holder_mult;
  ushort reserved[ 3 ];
} fnd_growth_t;

#define FND_COLLECTION_V2_SZ ( sizeof( fnd_collection_t ) + sizeof( fnd_growth_t ) )

typedef struct __attribute__((packed)) {
  tn_pubkey_t signer;
  uchar       sig[ 64 ];
  tn_pubkey_t producer;
  tn_hash_t   hash;
  ulong       block_time;
  signed char       x;
  uchar       w;
  signed char       dx;
  uchar       reserved[ 5 ];
} fnd_floor_rec_t;

typedef struct __attribute__((packed)) {
  uchar           account_type;
  uchar           state;
  uchar           signable;
  uchar           floors;
  uint            id;
  tn_pubkey_t     owner;
  ulong           minted_slot;
  fnd_floor_rec_t floor[];
} fnd_piece_t;

typedef struct __attribute__((packed)) {
  uint         instruction_type;
  ushort       collection_idx;
  ushort       reserved;
  fnd_params_t params;
  uchar        dev[ 32 ];
  uint         proof_size;
} fnd_init_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort piece_idx;
  ushort payer_idx;
  ushort dev_idx;
  uint   proof_size;
} fnd_mint_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort piece_idx;
  uchar  new_owner[ 32 ];
} fnd_transfer_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort piece_idx;
  ushort signer_idx;
  ushort signer_fnd_idx;
} fnd_sign_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort piece_idx;
  ushort payer_idx;
  ushort reserved;
  ulong  amount;
} fnd_foundation_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort piece_idx;
  ushort owner_idx;
  ushort dev_idx;
} fnd_demolish_args_t;

typedef struct __attribute__((packed)) {
  uint         instruction_type;
  ushort       collection_idx;
  ushort       reserved;
  fnd_params_t params;
} fnd_set_params_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  uchar  paused;
} fnd_set_paused_args_t;

typedef struct __attribute__((packed)) {
  uchar  tag;
  ushort wallet_idx;
  ushort to_idx;
  ulong  amount;
} fnd_pm_transfer_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ulong  amount;
  ushort from_idx;
  ushort to_idx;
} fnd_eoa_transfer_t;

typedef struct __attribute__((packed)) {
  ulong       event_type;
  uint        id;
  uchar       floors;
  uchar       reserved[ 3 ];
  tn_pubkey_t who;
  ulong       amount;
  ulong       slot;
} fnd_event_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort reserved;
  uchar  fnd_mint[ 32 ];
  uchar  fnd_reserve[ 32 ];
  uchar  wthru_reserve[ 32 ];
  uchar  lp_reserve[ 32 ];
  uchar  pool[ 32 ];
  ulong  fnd_per_mint;
  ulong  fnd_supply;
} fnd_set_fnd_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort wthru_program_idx;
  ushort wthru_vault_idx;
  ushort wthru_mint_idx;
  ushort fnd_mint_idx;
  ushort fnd_reserve_idx;
  ushort wthru_reserve_idx;
  ushort token_program_idx;
  ushort pool_idx;
  ushort vault_one_idx;
  ushort vault_two_idx;
} fnd_stage_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort fnd_reserve_idx;
  ushort wthru_reserve_idx;
  ushort lp_reserve_idx;
  ushort amm_program_idx;
  ushort pool_idx;
  ushort vault_one_idx;
  ushort vault_two_idx;
  ushort lp_mint_idx;
  ushort token_program_idx;
} fnd_pool_args_t;

typedef struct __attribute__((packed)) {
  uchar  tag;
  ushort a_idx;
  ushort b_idx;
  ushort authority_idx;
  ulong  amount;
} fnd_token_op_t;

typedef struct __attribute__((packed)) {
  uint   tag;
  ushort token_program_idx;
  ushort vault_idx;
  ushort mint_idx;
  ushort dest_idx;
} fnd_wthru_deposit_t;

typedef struct __attribute__((packed)) {
  uint   tag;
  ushort pool_idx;
  ushort depositor_idx;
  ushort one_idx;
  ushort two_idx;
  ushort lp_idx;
  ushort vault_one_idx;
  ushort vault_two_idx;
  ushort lp_mint_idx;
  ushort token_program_idx;
  ulong  max_one;
  ulong  max_two;
  ulong  min_lp;
} fnd_amm_add_t;


typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort holder_mult;
  ulong  cooldown_ns;
  ulong  guest_fee;
} fnd_set_growth_args_t;

typedef struct __attribute__((packed)) {
  uint   instruction_type;
  ushort collection_idx;
  ushort piece_idx;
  uchar  closed;
  uchar  reserved[ 3 ];
} fnd_set_guests_args_t;

#endif
