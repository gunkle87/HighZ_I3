#include "../includes/highz.h"
#include "primitives.h"
#include <stdlib.h>
#include <string.h>

#define FASTPATH_MIN_ACTIVE_GATES 3072u
#define FASTPATH_REGION_MIN_SIZE 128u
#define FASTPATH_REGION_MIN_SCHEDULED 64u
#define FASTPATH_REGION_MIN_DENSITY_PCT 80u
#define FASTPATH_REGION_ENGAGED_FLAG 0x80000000u
#define FASTPATH_REGION_SCHEDULED_MASK 0x7FFFFFFFu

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

static inline uint8_t is_strong_binary_state(uint8_t state)
	{
	return (uint8_t)(state == STATE_S_LOW || state == STATE_S_HIGH);
	}

static inline uint8_t should_engage_region(uint32_t region_size, uint32_t scheduled)
	{
	if (region_size < FASTPATH_REGION_MIN_SIZE || scheduled < FASTPATH_REGION_MIN_SCHEDULED)
		{
		return 0;
		}

	return (uint8_t)(((uint64_t)scheduled * 100u) >= ((uint64_t)region_size * FASTPATH_REGION_MIN_DENSITY_PCT));
	}

static void recompute_fastpath_nonbinary_counts(Breadboard* bb)
	{
	if (!bb->fastpath_region_nonbinary_counts || !bb->fastpath_region_boundary_offsets || !bb->fastpath_region_boundary_nets)
		{
		return;
		}

	for (uint32_t r = 0; r < bb->fastpath_region_count; r++)
		{
		uint32_t count = 0;
		for (uint32_t i = bb->fastpath_region_boundary_offsets[r]; i < bb->fastpath_region_boundary_offsets[r + 1]; i++)
			{
			uint32_t net = bb->fastpath_region_boundary_nets[i];
			if (!is_strong_binary_state(bb->net_melt[net].physical))
				{
				count++;
				}
			}

		bb->fastpath_region_nonbinary_counts[r] = count;
		}

	bb->fastpath_boundary_stale = 0;
	}

static uint32_t eval_current_stack_delta(Breadboard* bb)
	{
	uint32_t eval_count = 0;
	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		EvalFunc eval = bb->gate_eval_funcs[gid];
		if (eval)
			{
			eval(gid, bb);
			eval_count++;
			}

		}

	return eval_count;
	}

static uint32_t eval_current_stack_fastpath(Breadboard* bb)
	{
	uint32_t eval_count = 0;
	uint32_t engaged_region_count = 0;
	uint32_t* region_marks = bb->fastpath_region_marks;
	uint32_t* region_queue = bb->fastpath_region_queue;
	uint32_t* region_scheduled = bb->fastpath_region_scheduled_counts;
	uint32_t mark = bb->current_tick_id + 1u;
	if (!region_marks || !region_queue || !region_scheduled || !bb->fastpath_region_offsets || !bb->fastpath_region_order || !bb->fastpath_region_nonbinary_counts)
		{
		return eval_current_stack_delta(bb);
		}

	if (mark == 0)
		{
		memset(region_marks, 0, bb->fastpath_region_count * sizeof(uint32_t));
		memset(region_scheduled, 0, bb->fastpath_region_count * sizeof(uint32_t));
		mark = 1;
		}

	bb->fastpath_region_queue_top = 0;
	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		uint32_t rid = (bb->gate_region_ids ? bb->gate_region_ids[gid] : UINT32_MAX);
		if (rid == UINT32_MAX || rid >= bb->fastpath_region_count || bb->fastpath_region_nonbinary_counts[rid] > 0)
			{
			continue;
			}

		if (region_marks[rid] != mark)
			{
			region_marks[rid] = mark;
			region_scheduled[rid] = 1u;
			if (bb->fastpath_region_queue_top < bb->fastpath_region_count)
				{
				region_queue[bb->fastpath_region_queue_top++] = rid;
				}
			}
		else if ((region_scheduled[rid] & FASTPATH_REGION_SCHEDULED_MASK) < FASTPATH_REGION_SCHEDULED_MASK)
			{
			region_scheduled[rid] = ((region_scheduled[rid] & FASTPATH_REGION_SCHEDULED_MASK) + 1u);
			}
		}

	for (uint32_t q = 0; q < bb->fastpath_region_queue_top; q++)
		{
		uint32_t rid = region_queue[q];
		uint32_t start = bb->fastpath_region_offsets[rid];
		uint32_t end = bb->fastpath_region_offsets[rid + 1];
		uint32_t region_size = end - start;
		uint32_t scheduled = region_scheduled[rid] & FASTPATH_REGION_SCHEDULED_MASK;
		if (!should_engage_region(region_size, scheduled))
			{
			continue;
			}

		engaged_region_count++;
		region_scheduled[rid] = (scheduled | FASTPATH_REGION_ENGAGED_FLAG);
		for (uint32_t p = start; p < end; p++)
			{
			uint32_t rgid = bb->fastpath_region_order[p];
			EvalFunc eval = bb->gate_eval_funcs[rgid];
			if (eval)
				{
				eval(rgid, bb);
				eval_count++;
				}
			}
		}

	if (engaged_region_count == 0)
		{
		return eval_current_stack_delta(bb);
		}

	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		uint32_t rid = (bb->gate_region_ids ? bb->gate_region_ids[gid] : UINT32_MAX);
		if (rid != UINT32_MAX && rid < bb->fastpath_region_count && bb->fastpath_region_nonbinary_counts[rid] == 0 && (region_scheduled[rid] & FASTPATH_REGION_ENGAGED_FLAG))
			{
			continue;
			}

		{
		EvalFunc eval = bb->gate_eval_funcs[gid];
		if (eval)
			{
			eval(gid, bb);
			eval_count++;
			}

		}
		}

	return eval_count;
	}

void step_delta(Breadboard* bb)
	{
	uint8_t use_fastpath;
	bb->total_delta_cycles++;
	use_fastpath = (uint8_t)(bb->fastpath_mode != FASTPATH_OFF && bb->fastpath_region_count > 0 && bb->current_top >= FASTPATH_MIN_ACTIVE_GATES);
	if (use_fastpath && bb->fastpath_boundary_stale)
		{
		recompute_fastpath_nonbinary_counts(bb);
		}

	if (!use_fastpath)
		{
		bb->total_gate_evals += eval_current_stack_delta(bb);
		}
	else
		{
		bb->total_gate_evals += eval_current_stack_fastpath(bb);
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
				if (bb->fastpath_mode != FASTPATH_OFF && bb->fastpath_region_count > 0 && bb->fastpath_net_boundary_offsets && bb->fastpath_net_boundary_regions && bb->fastpath_region_nonbinary_counts)
					{
					if (!use_fastpath && bb->fastpath_boundary_stale)
						{
						goto skip_boundary_bookkeeping;
						}

					uint32_t bstart = bb->fastpath_net_boundary_offsets[n];
					uint32_t bend = bb->fastpath_net_boundary_offsets[n + 1];
					if (bstart != bend)
						{
						if (use_fastpath)
							{
							uint8_t old_binary = is_strong_binary_state(old_state);
							uint8_t new_binary = is_strong_binary_state(new_state);
							if (old_binary != new_binary)
								{
								for (uint32_t bi = bstart; bi < bend; bi++)
									{
									uint32_t rid = bb->fastpath_net_boundary_regions[bi];
									if (rid >= bb->fastpath_region_count)
										{
										continue;
										}

									if (new_binary)
										{
										if (bb->fastpath_region_nonbinary_counts[rid] > 0)
											{
											bb->fastpath_region_nonbinary_counts[rid]--;
											}
										}
									else
										{
										bb->fastpath_region_nonbinary_counts[rid]++;
										}
									}
								}
							}
						else
							{
							bb->fastpath_boundary_stale = 1;
							}
						}
					}
skip_boundary_bookkeeping:
				;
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
