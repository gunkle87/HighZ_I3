#include "../includes/highz.h"
#include "primitives.h"

const uint8_t Resolve_LUT[16] =
	{
	STATE_HI_Z,   STATE_W_LOW,  STATE_W_HIGH, STATE_W_X,
	STATE_S_LOW,  STATE_S_LOW,  STATE_S_LOW,  STATE_S_LOW,
	STATE_S_HIGH, STATE_S_HIGH, STATE_S_HIGH, STATE_S_HIGH,
	STATE_S_X,    STATE_S_X,    STATE_S_X,    STATE_S_X
	};

static inline uint8_t get_net_nibble(Breadboard* bb, uint32_t net_id)
	{
	uint8_t byte = bb->net_matrix[net_id >> 1];
	return (net_id & 1) ? (byte >> 4) : (byte & MAILBAG_MASK);
	}

static inline void set_net_nibble(Breadboard* bb, uint32_t net_id, uint8_t val)
	{
	uint32_t idx = net_id >> 1;
	if (net_id & 1)
		{
		bb->net_matrix[idx] = (bb->net_matrix[idx] & MAILBAG_MASK) | (val << 4);
		}
	else
		{
		bb->net_matrix[idx] = (bb->net_matrix[idx] & (uint8_t)~MAILBAG_MASK) | (val & MAILBAG_MASK);
		}

	}

static inline void trigger_events(Breadboard* bb, uint32_t net_id)
	{
	uint32_t start = bb->net_adj_offsets[net_id];
	uint32_t count = bb->net_adj_counts[net_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint32_t gate_id = bb->adj_array[start + i];
		Gate* g = &bb->gate_matrix[gate_id];
		if (g->last_touch != bb->current_tick_id)
			{
			if (bb->next_top < bb->gate_count)
				{
				g->last_touch = bb->current_tick_id;
				bb->next_stack[bb->next_top++] = gate_id;
				}

			}

		}

	}

void step_delta(Breadboard* bb)
	{
	bb->total_delta_cycles++;
	bb->total_gate_evals += bb->current_top;

	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		Gate* g = &bb->gate_matrix[bb->current_stack[i]];
		if (g->eval_func)
			{
			g->eval_func(g, bb);
			}

		}

	for (uint32_t i = 0; i < bb->dirty_top; i++)
		{
		uint32_t n = bb->dirty_nets[i];
		uint8_t mailbag = get_net_nibble(bb, n);
		uint8_t new_state = Resolve_LUT[mailbag & MAILBAG_MASK];
		uint8_t old_state = bb->net_matrix_physical[n];

		if (new_state != old_state)
			{
			bb->net_matrix_physical[n] = new_state;
			trigger_events(bb, n);
			}

		set_net_nibble(bb, n, 0);
		bb->net_dirty[n] = 0;
		}

	bb->dirty_top = 0;

	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		Gate* g = &bb->gate_matrix[bb->current_stack[i]];
		if (g->type == GATE_DFF_P || g->type == GATE_DFF_N || g->type == GATE_DFF_AR || g->type == GATE_DLATCH)
			{
			uint32_t clk_net = bb->pin_array[g->input_offset];
			g->last_state = bb->net_matrix_physical[clk_net];
			}
		else if (g->type == GATE_SRAM)
			{
			uint32_t we_net = bb->pin_array[g->input_offset];
			if (is_high(bb->net_matrix_physical[we_net]))
				{
				uint32_t d_net = bb->pin_array[g->input_offset + 1];
				g->last_state = bb->net_matrix_physical[d_net];
				}

			}

		}

	bb->current_top = bb->next_top;
	uint32_t* temp = bb->current_stack;
	bb->current_stack = bb->next_stack;
	bb->next_stack = temp;

	bb->next_top = 0;
	bb->current_tick_id++;
	}
