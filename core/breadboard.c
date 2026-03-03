#include "../includes/highz.h"
#include "primitives.h"
#include <string.h>

#define FASTPATH_REGION_MARK_MASK 0x7FFFFFFFu
#define FASTPATH_REGION_ENGAGED_FLAG 0x80000000u
#define FASTPATH_MIN_ACTIVE_GATES 16u
#define FASTPATH_SKIP_REASON_NONE 0u
#define FASTPATH_SKIP_REASON_NO_REGION_MIN 1u
#define FASTPATH_SKIP_REASON_NO_ENGAGE_AFTER_BOUNDARY 2u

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

static inline uint8_t is_binary_known(uint8_t state)
	{
	return (uint8_t)(state == STATE_S_LOW || state == STATE_S_HIGH || state == STATE_W_LOW || state == STATE_W_HIGH);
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

static uint32_t eval_current_stack_fastpath(Breadboard* bb, uint32_t* engaged_region_count_out, uint8_t* skip_reason_out)
	{
	uint32_t eval_count = 0;
	uint32_t mark = (bb->current_tick_id & FASTPATH_REGION_MARK_MASK) + 1u;
	uint32_t schedule_mark = bb->current_tick_id + 1u;
	uint32_t engaged_regions = 0;
	uint8_t has_region_meeting_min = 0;

	if (engaged_region_count_out)
		{
		*engaged_region_count_out = 0;
		}

	if (skip_reason_out)
		{
		*skip_reason_out = FASTPATH_SKIP_REASON_NONE;
		}

	if (!bb->gate_region_ids || !bb->fastpath_region_offsets || !bb->fastpath_region_order ||
		!bb->fastpath_region_queue || !bb->fastpath_region_marks || !bb->fastpath_region_scheduled_counts ||
		!bb->fastpath_region_sizes || !bb->fastpath_region_min_engage_schedules || !bb->fastpath_gate_schedule_marks)
		{
		return eval_current_stack_delta(bb);
		}

	if (mark > FASTPATH_REGION_MARK_MASK)
		{
		for (uint32_t r = 0; r < bb->fastpath_region_count; r++)
			{
			bb->fastpath_region_marks[r] = 0;
			}

		mark = 1u;
		}

	if (schedule_mark == 0)
		{
		memset(bb->fastpath_gate_schedule_marks, 0, bb->gate_count * sizeof(uint32_t));
		schedule_mark = 1u;
		}

	bb->fastpath_region_queue_top = 0;
	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		bb->fastpath_gate_schedule_marks[gid] = schedule_mark;
		uint32_t rid = bb->gate_region_ids[gid];
		if (rid == UINT32_MAX || rid >= bb->fastpath_region_count)
			{
			continue;
			}

		if ((bb->fastpath_region_marks[rid] & FASTPATH_REGION_MARK_MASK) != mark)
			{
			bb->fastpath_region_marks[rid] = mark;
			bb->fastpath_region_scheduled_counts[rid] = 0;
			if (bb->fastpath_region_queue_top < bb->fastpath_region_count)
				{
				bb->fastpath_region_queue[bb->fastpath_region_queue_top++] = rid;
				}
			}

		bb->fastpath_region_scheduled_counts[rid]++;
		}

	if (bb->fastpath_region_queue_top == 0)
		{
		return eval_current_stack_delta(bb);
		}

	bb->fastpath_candidate_regions += bb->fastpath_region_queue_top;
	for (uint32_t q = 0; q < bb->fastpath_region_queue_top; q++)
		{
		uint32_t rid = bb->fastpath_region_queue[q];
		uint32_t scheduled = bb->fastpath_region_scheduled_counts[rid];
		uint32_t min_schedule = bb->fastpath_region_min_engage_schedules[rid];

		if (scheduled > bb->fastpath_max_scheduled_gates)
			{
			bb->fastpath_max_scheduled_gates = scheduled;
			}

		if (scheduled >= min_schedule)
			{
			has_region_meeting_min = 1;
			}
		}

	if (!has_region_meeting_min)
		{
		if (skip_reason_out)
			{
			*skip_reason_out = FASTPATH_SKIP_REASON_NO_REGION_MIN;
			}

		return eval_current_stack_delta(bb);
		}

	for (uint32_t q = 0; q < bb->fastpath_region_queue_top; q++)
		{
		uint32_t rid = bb->fastpath_region_queue[q];
		uint32_t start = bb->fastpath_region_offsets[rid];
		uint32_t end = bb->fastpath_region_offsets[rid + 1];
		uint32_t region_size = bb->fastpath_region_sizes[rid];
		uint32_t scheduled = bb->fastpath_region_scheduled_counts[rid];
		uint32_t min_schedule = bb->fastpath_region_min_engage_schedules[rid];
		uint8_t engage = 1;
		if (scheduled < min_schedule)
			{
			continue;
			}

		if (region_size == 0 || start >= end)
			{
			continue;
			}

		if (engage && bb->fastpath_region_boundary_offsets && bb->fastpath_region_boundary_nets)
			{
			for (uint32_t bi = bb->fastpath_region_boundary_offsets[rid]; bi < bb->fastpath_region_boundary_offsets[rid + 1]; bi++)
				{
				uint32_t net = bb->fastpath_region_boundary_nets[bi];
				if (net < bb->net_count && !is_binary_known(bb->net_melt[net].physical))
					{
					engage = 0;
					break;
					}
				}
			}

		if (!engage)
			{
			continue;
			}

		bb->fastpath_region_marks[rid] = mark | FASTPATH_REGION_ENGAGED_FLAG;
		engaged_regions++;
		for (uint32_t i = start; i < end; i++)
			{
			uint32_t gid = bb->fastpath_region_order[i];
			if (bb->fastpath_gate_schedule_marks[gid] != schedule_mark)
				{
				continue;
				}

			EvalFunc eval = bb->gate_eval_funcs[gid];
			if (eval)
				{
				eval(gid, bb);
				eval_count++;
				}
			}
		}

	if (engaged_regions == 0)
		{
		if (skip_reason_out)
			{
			*skip_reason_out = FASTPATH_SKIP_REASON_NO_ENGAGE_AFTER_BOUNDARY;
			}

		return eval_current_stack_delta(bb);
		}

	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		uint32_t rid = bb->gate_region_ids[gid];
		EvalFunc eval;
		if (rid != UINT32_MAX && rid < bb->fastpath_region_count)
			{
			uint32_t mark_state = bb->fastpath_region_marks[rid];
			if ((mark_state & FASTPATH_REGION_MARK_MASK) == mark && (mark_state & FASTPATH_REGION_ENGAGED_FLAG))
				{
				continue;
				}
			}

		eval = bb->gate_eval_funcs[gid];
		if (eval)
			{
			eval(gid, bb);
			eval_count++;
			}
		}

	if (engaged_region_count_out)
		{
		*engaged_region_count_out = engaged_regions;
		}

	return eval_count;
	}

void step_delta(Breadboard* bb)
	{
	uint32_t eval_count;
	uint8_t use_fastpath;
	uint8_t skip_reason = FASTPATH_SKIP_REASON_NONE;
	uint32_t engaged_regions = 0;

	bb->total_delta_cycles++;
	use_fastpath = (uint8_t)(bb->fastpath_mode != FASTPATH_OFF && bb->fastpath_circuit_enabled && bb->fastpath_region_count > 0);
	if (use_fastpath)
		{
		if (bb->current_top < FASTPATH_MIN_ACTIVE_GATES)
			{
			bb->fastpath_skip_low_active++;
			eval_count = eval_current_stack_delta(bb);
			}
		else if (bb->fastpath_global_min_engage_schedule > 0 && bb->current_top < bb->fastpath_global_min_engage_schedule)
			{
			bb->fastpath_skip_no_region_meets_min++;
			eval_count = eval_current_stack_delta(bb);
			}
		else
			{
			bb->fastpath_candidate_deltas++;
			eval_count = eval_current_stack_fastpath(bb, &engaged_regions, &skip_reason);
			if (engaged_regions > 0)
				{
				bb->fastpath_engaged_deltas++;
				bb->fastpath_engaged_regions += engaged_regions;
				}
			else if (skip_reason == FASTPATH_SKIP_REASON_NO_REGION_MIN)
				{
				bb->fastpath_skip_no_region_meets_min++;
				}
			else if (skip_reason == FASTPATH_SKIP_REASON_NO_ENGAGE_AFTER_BOUNDARY)
				{
				bb->fastpath_skip_no_engage_after_boundary++;
				}
			}
		}
	else
		{
		eval_count = eval_current_stack_delta(bb);
		}

	bb->total_gate_evals += eval_count;

	{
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
	}

	for (uint32_t i = 0; i < bb->current_top; i++)
		{
		uint32_t gid = bb->current_stack[i];
		uint8_t type = bb->gate_types[gid];
		if (type == GATE_DFF_P || type == GATE_DFF_N || type == GATE_DFF_AR || type == GATE_DLATCH)
			{
			uint32_t clk_net = bb->pin_array[bb->gate_input_offsets[gid]];
			bb->gate_last_states[gid] = bb->net_melt[clk_net].physical;
			}
		else if (type == GATE_SRAM)
			{
			uint32_t we_net = bb->pin_array[bb->gate_input_offsets[gid]];
			if (is_high(bb->net_melt[we_net].physical))
				{
				uint32_t d_net = bb->pin_array[bb->gate_input_offsets[gid] + 1];
				bb->gate_last_states[gid] = bb->net_melt[d_net].physical;
				}

			}
		}

	bb->current_top = bb->next_top;
	{
	uint32_t* temp = bb->current_stack;
	bb->current_stack = bb->next_stack;
	bb->next_stack = temp;
	}

	bb->next_top = 0;
	bb->current_tick_id++;
	}
