#ifndef HIGHZ_H
#define HIGHZ_H

#include <stdint.h>

// 4-Lane Drive Strength (Input/Output Nibble)
#define LANE_SH 0x8 // Strong High
#define LANE_SL 0x4 // Strong Low
#define LANE_WH 0x2 // Weak High
#define LANE_WL 0x1 // Weak Low

// Physical State Resolution (3-Bit)
#define STATE_HI_Z   0 // 000
#define STATE_W_LOW  1 // 001
#define STATE_W_HIGH 2 // 010
#define STATE_W_X    3 // 011
#define STATE_UNINIT 4 // 100 (Cold state)
#define STATE_S_LOW  5 // 101
#define STATE_S_HIGH 6 // 110
#define STATE_S_X    7 // 111 (Fatal)

// Forward Declaration
struct Breadboard;

typedef struct Gate
	{
	uint8_t type;
	uint32_t input_offset;
	uint32_t input_count;
	uint32_t output_net;
	uint32_t last_touch;
	void (*eval_func)(struct Gate*, struct Breadboard*); // Native-Speed Dispatch
	} Gate;

typedef struct Breadboard
	{
	uint8_t* net_matrix;          // 4-bit Mailbags (SH|SL|WH|WL)
	uint8_t* net_matrix_physical; // 3-bit Physical States (STATE_*)
	uint8_t* net_dirty;
	uint32_t* dirty_nets;
	uint32_t  dirty_top;
	uint32_t  net_count;
	
	Gate* gate_matrix;
	uint32_t  gate_count;

	uint32_t* pin_array;           // Input pin net IDs
	uint32_t  pin_top;
	uint32_t  pin_capacity;
	uint32_t* adj_array;           // Adjacency: Net -> Gates
	uint32_t* net_adj_offsets;
	uint32_t* net_adj_counts;

	uint32_t* current_stack;
	uint32_t  current_top;
	uint32_t* next_stack;
	uint32_t  next_top;

	uint32_t  current_tick_id;
	} Breadboard;

int init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count);

void destroy_breadboard(Breadboard* bb);

void bind_gate_function(Gate* g, uint8_t type);

int link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count);

void step_delta(Breadboard* bb);

#endif
