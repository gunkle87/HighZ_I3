#include "../includes/highz.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

#define ALIGN_64(x) (((x) + 63) & ~63)

int init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count)
	{
	memset(bb, 0, sizeof(Breadboard));

	bb->net_count = net_count;
	bb->gate_count = gate_count;

	if (net_count > 0)
		{
		bb->net_melt = (NetMelt*)_aligned_malloc(ALIGN_64(net_count * sizeof(NetMelt)), 64);
		if (bb->net_melt) memset(bb->net_melt, 0, net_count * sizeof(NetMelt));
		}
	
	if (gate_count > 0)
		{
		size_t sz_types   = ALIGN_64(gate_count * sizeof(uint8_t));
		size_t sz_outputs = ALIGN_64(gate_count * sizeof(uint32_t));
		size_t sz_offsets = ALIGN_64(gate_count * sizeof(uint32_t));
		size_t sz_counts  = ALIGN_64(gate_count * sizeof(uint32_t));
		size_t sz_states  = ALIGN_64(gate_count * sizeof(uint8_t));
		size_t sz_touches = ALIGN_64(gate_count * sizeof(uint32_t));
		size_t sz_funcs   = ALIGN_64(gate_count * sizeof(EvalFunc));

		size_t total_hot_size = sz_types + sz_outputs + sz_offsets + sz_counts + sz_states + sz_touches + sz_funcs;
		bb->gate_hot_block = _aligned_malloc(total_hot_size, 64);

		if (bb->gate_hot_block)
			{
			memset(bb->gate_hot_block, 0, total_hot_size);
			uint8_t* ptr = (uint8_t*)bb->gate_hot_block;
			bb->gate_types         = ptr; ptr += sz_types;
			bb->gate_output_nets   = (uint32_t*)ptr; ptr += sz_outputs;
			bb->gate_input_offsets = (uint32_t*)ptr; ptr += sz_offsets;
			bb->gate_input_counts  = (uint32_t*)ptr; ptr += sz_counts;
			bb->gate_last_states   = ptr; ptr += sz_states;
			bb->gate_last_touches  = (uint32_t*)ptr; ptr += sz_touches;
			bb->gate_eval_funcs    = (EvalFunc*)ptr;
			}

		}

	if (net_count > 0)
		{
		size_t vector_size = ((net_count + 63) / 64) * sizeof(uint64_t);
		bb->net_adj_offsets = (uint32_t*)_aligned_malloc(ALIGN_64(net_count * sizeof(uint32_t)), 64);
		bb->net_adj_counts  = (uint32_t*)_aligned_malloc(ALIGN_64(net_count * sizeof(uint32_t)), 64);
		bb->dirty_vector    = (uint64_t*)_aligned_malloc(ALIGN_64(vector_size), 64);
		if (bb->net_adj_offsets) memset(bb->net_adj_offsets, 0, net_count * sizeof(uint32_t));
		if (bb->net_adj_counts)  memset(bb->net_adj_counts,  0, net_count * sizeof(uint32_t));
		if (bb->dirty_vector)    memset(bb->dirty_vector,    0, vector_size);
		}

	if (pin_count > 0)
		{
		bb->pin_array = (uint32_t*)_aligned_malloc(ALIGN_64(pin_count * sizeof(uint32_t)), 64);
		if (bb->pin_array) memset(bb->pin_array, 0, pin_count * sizeof(uint32_t));
		}

	if (adj_count > 0)
		{
		bb->adj_array = (uint32_t*)_aligned_malloc(ALIGN_64(adj_count * sizeof(uint32_t)), 64);
		if (bb->adj_array) memset(bb->adj_array, 0, adj_count * sizeof(uint32_t));
		}

	if (gate_count > 0)
		{
		bb->current_stack = (uint32_t*)_aligned_malloc(ALIGN_64(gate_count * sizeof(uint32_t)), 64);
		bb->next_stack    = (uint32_t*)_aligned_malloc(ALIGN_64(gate_count * sizeof(uint32_t)), 64);
		bb->gate_region_ids = (uint32_t*)_aligned_malloc(ALIGN_64(gate_count * sizeof(uint32_t)), 64);
		bb->fastpath_gate_schedule_marks = (uint32_t*)_aligned_malloc(ALIGN_64(gate_count * sizeof(uint32_t)), 64);
		if (bb->current_stack) memset(bb->current_stack, 0, gate_count * sizeof(uint32_t));
		if (bb->next_stack)    memset(bb->next_stack,    0, gate_count * sizeof(uint32_t));
		if (bb->gate_region_ids) memset(bb->gate_region_ids, 0xFF, gate_count * sizeof(uint32_t));
		if (bb->fastpath_gate_schedule_marks) memset(bb->fastpath_gate_schedule_marks, 0, gate_count * sizeof(uint32_t));
		}

	if ((net_count > 0 && !bb->net_melt) || 
		(gate_count > 0 && !bb->gate_hot_block) || 
		(net_count > 0 && !bb->net_adj_offsets) || 
		(net_count > 0 && !bb->net_adj_counts) || 
		(pin_count > 0 && !bb->pin_array) || 
		(adj_count > 0 && !bb->adj_array) || 
		(gate_count > 0 && !bb->current_stack) || 
		(gate_count > 0 && !bb->next_stack) || 
		(gate_count > 0 && !bb->gate_region_ids) || 
		(gate_count > 0 && !bb->fastpath_gate_schedule_marks) || 
		(net_count > 0 && !bb->dirty_vector))
		{
		destroy_breadboard(bb);
		return -1;
		}
	
	bb->pin_top = 0;
	bb->pin_capacity = pin_count;
	bb->current_top = 0;
	bb->next_top = 0;
	bb->current_tick_id = 0;
	bb->total_delta_cycles = 0;
	bb->total_gate_evals = 0;
	bb->fastpath_mode = FASTPATH_OFF;
	bb->fastpath_circuit_enabled = 0;
	bb->fastpath_region_count = 0;
	bb->fastpath_region_queue_top = 0;
	bb->fastpath_min_region_schedule = 8;
	bb->fastpath_global_min_engage_schedule = 0;
	bb->fastpath_dense_numer = 1;
	bb->fastpath_dense_denom = 4;
	bb->fastpath_admissible_gate_count = 0;
	bb->fastpath_admissible_coverage_bp = 0;
	bb->fastpath_candidate_deltas = 0;
	bb->fastpath_engaged_deltas = 0;
	bb->fastpath_candidate_regions = 0;
	bb->fastpath_engaged_regions = 0;
	bb->fastpath_skip_low_active = 0;
	bb->fastpath_skip_no_region_meets_min = 0;
	bb->fastpath_skip_no_engage_after_boundary = 0;
	bb->fastpath_max_scheduled_gates = 0;

	if (bb->net_melt)
		{
		for (uint32_t i = 0; i < net_count; i++)
			{
			bb->net_melt[i].physical = STATE_UNINIT;
			}

		}

	if (bb->gate_hot_block)
		{
		for (uint32_t i = 0; i < gate_count; i++)
			{
			bb->gate_last_touches[i] = UINT32_MAX;
			bb->gate_last_states[i]  = STATE_UNINIT;
			}

		}

	return 0;
	}

void destroy_breadboard(Breadboard* bb)
	{
	if (bb->net_melt)          _aligned_free(bb->net_melt);
	if (bb->gate_hot_block)    _aligned_free(bb->gate_hot_block);
	if (bb->net_adj_offsets)   _aligned_free(bb->net_adj_offsets);
	if (bb->net_adj_counts)    _aligned_free(bb->net_adj_counts);
	if (bb->pin_array)         _aligned_free(bb->pin_array);
	if (bb->adj_array)         _aligned_free(bb->adj_array);
	if (bb->current_stack)     _aligned_free(bb->current_stack);
	if (bb->next_stack)        _aligned_free(bb->next_stack);
	if (bb->gate_region_ids)   _aligned_free(bb->gate_region_ids);
	if (bb->fastpath_gate_schedule_marks) _aligned_free(bb->fastpath_gate_schedule_marks);
	if (bb->dirty_vector)      _aligned_free(bb->dirty_vector);
	if (bb->fastpath_region_offsets) _aligned_free(bb->fastpath_region_offsets);
	if (bb->fastpath_region_order) _aligned_free(bb->fastpath_region_order);
	if (bb->fastpath_region_queue) _aligned_free(bb->fastpath_region_queue);
	if (bb->fastpath_region_marks) _aligned_free(bb->fastpath_region_marks);
	if (bb->fastpath_region_scheduled_counts) _aligned_free(bb->fastpath_region_scheduled_counts);
	if (bb->fastpath_region_sizes) _aligned_free(bb->fastpath_region_sizes);
	if (bb->fastpath_region_min_engage_schedules) _aligned_free(bb->fastpath_region_min_engage_schedules);
	if (bb->fastpath_region_boundary_offsets) _aligned_free(bb->fastpath_region_boundary_offsets);
	if (bb->fastpath_region_boundary_nets) _aligned_free(bb->fastpath_region_boundary_nets);
	if (bb->fastpath_net_boundary_offsets) _aligned_free(bb->fastpath_net_boundary_offsets);
	if (bb->fastpath_net_boundary_regions) _aligned_free(bb->fastpath_net_boundary_regions);
	
	memset(bb, 0, sizeof(Breadboard));
	}
