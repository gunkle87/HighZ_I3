#ifndef HIGHZ_H
#define HIGHZ_H

#include <stdint.h>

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

struct Breadboard;

typedef struct Gate
	{
	uint8_t type;
	uint8_t last_state;
	uint32_t input_offset;
	uint32_t input_count;
	uint32_t output_net;
	uint32_t last_touch;
	void (*eval_func)(struct Gate*, struct Breadboard*);
	} Gate;

typedef struct Breadboard
	{
	uint8_t* net_matrix;
	uint8_t* net_matrix_physical;
	uint8_t* net_dirty;
	uint32_t* dirty_nets;
	uint32_t  dirty_top;
	uint32_t  net_count;
	
	Gate* gate_matrix;
	uint32_t  gate_count;

	uint32_t* pin_array;
	uint32_t  pin_top;
	uint32_t  pin_capacity;
	uint32_t* adj_array;
	uint32_t* net_adj_offsets;
	uint32_t* net_adj_counts;

	uint32_t* current_stack;
	uint32_t  current_top;
	uint32_t* next_stack;
	uint32_t  next_top;

	uint32_t  current_tick_id;

	uint64_t  total_delta_cycles;
	uint64_t  total_gate_evals;
	} Breadboard;

int init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count);

void destroy_breadboard(Breadboard* bb);

void bind_gate_function(Gate* g, uint8_t type);

int link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count);

void step_delta(Breadboard* bb);

static inline uint8_t is_high(uint8_t s)
	{
	return (uint8_t)((s & 0x02u) && !(s & 0x01u));
	}

static inline uint8_t is_low(uint8_t s)
	{
	return (uint8_t)((s & 0x01u) && !(s & 0x02u));
	}

#endif
