#ifndef HIGHZ_H
#define HIGHZ_H

#include <stdint.h>

#ifdef _MSC_VER
#include <intrin.h>
static __inline uint32_t CTZ64(uint64_t x) { unsigned long r; _BitScanForward64(&r, x); return r; }
#else
#define CTZ64(x) __builtin_ctzll(x)
#endif

// Drive Strength Lanes
#define LANE_WL 0x1
#define LANE_WH 0x2
#define LANE_SL 0x4
#define LANE_SH 0x8
#define MAILBAG_MASK (LANE_WL | LANE_WH | LANE_SL | LANE_SH)

typedef enum PhysicalState
	{
	STATE_HI_Z   = 0,
	STATE_W_LOW  = 1,
	STATE_W_HIGH = 2,
	STATE_W_X    = 3,
	STATE_UNINIT = 4,
	STATE_S_LOW  = 5,
	STATE_S_HIGH = 6,
	STATE_S_X    = 7
	} PhysicalState;

typedef enum GateType
	{
	GATE_AND      = 0,
	GATE_OR       = 1,
	GATE_NAND     = 2,
	GATE_NOR      = 3,
	GATE_XOR      = 4,
	GATE_XNOR     = 5,
	GATE_NOT      = 6,
	GATE_TRISTATE = 7,
	GATE_PULLUP,
	GATE_PULLDOWN,
	GATE_DFF_P,
	GATE_DFF_N,
	GATE_DLATCH,
	GATE_DFF_AR,
	GATE_SRAM
	} GateType;

typedef enum FastPathMode
	{
	FASTPATH_OFF = 0,
	FASTPATH_ON_VERIFY = 1,
	FASTPATH_ON = 2
	} FastPathMode;

struct Breadboard;

typedef void (*EvalFunc)(uint32_t gate_id, struct Breadboard* bb);

typedef struct NetMelt
	{
	uint8_t mailbag;        // 4-bit accumulation (expanded to 1-byte for speed)
	uint8_t physical;       // 3-bit PhysicalState
	uint8_t reserved[2];    // Alignment to 4 bytes
	} NetMelt;

typedef struct Breadboard
	{
	// -------------------------------------------------------------------------
	// HOT DATA: Evaluated every gate evaluation or net resolution
	// -------------------------------------------------------------------------
	
	// Execution Stacks
	uint32_t* current_stack;
	uint32_t* next_stack;
	uint64_t* dirty_vector;
	uint32_t  current_top;
	uint32_t  next_top;
	uint32_t  current_tick_id;

	// Melt-Phase Data (Grouped & Aligned)
	NetMelt*  net_melt;

	// Gate SoA (Hot: types, output_nets, input_offsets are contiguous)
	uint8_t*  gate_types;
	uint32_t* gate_output_nets;
	uint32_t* gate_input_offsets;
	
	uint32_t* gate_input_counts;
	uint8_t*  gate_last_states;
	uint32_t* gate_last_touches;
	EvalFunc* gate_eval_funcs;

	// Padding Buffer (64-byte boundary to prevent false sharing with cold data)
	uint8_t   cold_padding[64];

	// -------------------------------------------------------------------------
	// COLD DATA: Topology & Metadata (Accessed during setup/triggering)
	// -------------------------------------------------------------------------
	
	uint32_t* pin_array;
	uint32_t* adj_array;
	uint32_t* net_adj_offsets;
	uint32_t* net_adj_counts;
	
	uint32_t  net_count;
	uint32_t  gate_count;
	uint32_t  pin_top;
	uint32_t  pin_capacity;

	uint64_t  total_delta_cycles;
	uint64_t  total_gate_evals;

	uint8_t   fastpath_mode;
	uint8_t   fastpath_circuit_enabled;
	uint8_t   reserved_flags[2];
	uint32_t  fastpath_region_count;
	uint32_t  fastpath_region_queue_top;
	uint32_t  fastpath_min_region_schedule;
	uint32_t  fastpath_global_min_engage_schedule;
	uint32_t  fastpath_dense_numer;
	uint32_t  fastpath_dense_denom;
	uint32_t  fastpath_admissible_gate_count;
	uint32_t  fastpath_admissible_coverage_bp;
	uint64_t  fastpath_candidate_deltas;
	uint64_t  fastpath_engaged_deltas;
	uint64_t  fastpath_candidate_regions;
	uint64_t  fastpath_engaged_regions;
	uint64_t  fastpath_skip_low_active;
	uint64_t  fastpath_skip_no_region_meets_min;
	uint64_t  fastpath_skip_no_engage_after_boundary;
	uint32_t  fastpath_max_scheduled_gates;
	uint32_t* gate_region_ids;
	uint32_t* fastpath_gate_schedule_marks;
	uint32_t* fastpath_region_offsets;
	uint32_t* fastpath_region_order;
	uint32_t* fastpath_region_queue;
	uint32_t* fastpath_region_marks;
	uint32_t* fastpath_region_scheduled_counts;
	uint32_t* fastpath_region_sizes;
	uint32_t* fastpath_region_min_engage_schedules;
	uint32_t* fastpath_region_boundary_offsets;
	uint32_t* fastpath_region_boundary_nets;
	uint32_t* fastpath_net_boundary_offsets;
	uint32_t* fastpath_net_boundary_regions;

	// Internal Pointers for Monolithic Aligned Blocks (for free() only)
	void*     gate_hot_block;
	} Breadboard;

int init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count);

void destroy_breadboard(Breadboard* bb);

void bind_gate_function(Breadboard* bb, uint32_t gate_id, uint8_t type);

int link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count);

void step_delta(Breadboard* bb);

void set_fastpath_mode(Breadboard* bb, uint8_t mode);
int finalize_fastpath_regions(Breadboard* bb);

static inline uint8_t is_high(uint8_t s)
	{
	return (uint8_t)((s & 0x02u) && !(s & 0x01u));
	}

static inline uint8_t is_low(uint8_t s)
	{
	return (uint8_t)((s & 0x01u) && !(s & 0x02u));
	}

#endif
