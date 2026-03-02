#include "../includes/highz.h"
#include "primitives.h"

const uint8_t Resolve_LUT[16] =
	{
	STATE_HI_Z,   STATE_W_LOW,  STATE_W_HIGH, STATE_W_X,
	STATE_S_LOW,  STATE_S_LOW,  STATE_S_LOW,  STATE_S_LOW,
	STATE_S_HIGH, STATE_S_HIGH, STATE_S_HIGH, STATE_S_HIGH,
	STATE_S_X,    STATE_S_X,    STATE_S_X,    STATE_S_X
	};

static inline void trigger_events(Breadboard* bb, uint32_t net_id)
	{
	uint32_t start = bb->net_adj_offsets[net_id];
	uint32_t count = bb->net_adj_counts[net_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint32_t gate_id = bb->adj_array[start + i];
		if (bb->gate_last_touches[gate_id] != bb->current_tick_id)
			{
			if (bb->next_top < bb->gate_count)
				{
				bb->gate_last_touches[gate_id] = bb->current_tick_id;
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
		uint32_t gid = bb->current_stack[i];
		EvalFunc eval = bb->gate_eval_funcs[gid];
		if (eval)
			{
			eval(gid, bb);
			}

		}

	uint32_t num_words = (bb->net_count + 63) / 64;
	for (uint32_t w_idx = 0; w_idx < num_words; w_idx++)
		{
		uint64_t w = bb->dirty_vector[w_idx];
		if (w == 0) continue;

		while (w != 0)
			{
			uint32_t bit_idx = (uint32_t)CTZ64(w);
			uint32_t n = (w_idx << 6) | bit_idx;
			NetMelt* nm = &bb->net_melt[n];
			
			uint8_t new_state = Resolve_LUT[nm->mailbag & MAILBAG_MASK];
			uint8_t old_state = nm->physical;

			if (new_state != old_state)
				{
				nm->physical = new_state;
				trigger_events(bb, n);
				}

			nm->mailbag = 0;
			w &= (w - 1);
			}

		bb->dirty_vector[w_idx] = 0;
		}

	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		uint8_t type = bb->gate_types[gid];
		if (type == GATE_DFF_P || type == GATE_DFF_N || type == GATE_DFF_AR || type == GATE_DLATCH)
			{
			uint32_t clk_net = bb->pin_array[bb->gate_input_offsets[gid]];
			bb->gate_last_states[gid] = (uint8_t)((bb->gate_last_states[gid] & 0xF0) | (bb->net_melt[clk_net].physical & 0x0F));
			}
		else if (type == GATE_SRAM)
			{
			uint32_t we_net = bb->pin_array[bb->gate_input_offsets[gid]];
			if (is_high(bb->net_melt[we_net].physical))
				{
				uint32_t d_net = bb->pin_array[bb->gate_input_offsets[gid] + 1];
				bb->gate_last_states[gid] = (uint8_t)((bb->gate_last_states[gid] & 0xF0) | (bb->net_melt[d_net].physical & 0x0F));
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
