#include "../includes/highz.h"
#include "primitives.h"
#include <limits.h>
#include <malloc.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define ALIGN_64(x) (((x) + 63) & ~63)
#define FASTPATH_REGION_NONE UINT32_MAX

static inline uint8_t is_sequential_type(uint8_t type)
	{
	return (uint8_t)(type == GATE_DFF_P || type == GATE_DFF_N || type == GATE_DFF_AR || type == GATE_DLATCH || type == GATE_SRAM);
	}

static inline uint8_t is_fastpath_gate_type(uint8_t type)
	{
	if (is_sequential_type(type))
		{
		return 0;
		}

	if (type == GATE_TRISTATE)
		{
		return 0;
		}

	return (uint8_t)(type <= GATE_PULLDOWN);
	}

static void free_fastpath_layout(Breadboard* bb)
	{
	if (bb->fastpath_region_offsets)
		{
		_aligned_free(bb->fastpath_region_offsets);
		bb->fastpath_region_offsets = NULL;
		}

	if (bb->fastpath_region_order)
		{
		_aligned_free(bb->fastpath_region_order);
		bb->fastpath_region_order = NULL;
		}

	if (bb->fastpath_region_queue)
		{
		_aligned_free(bb->fastpath_region_queue);
		bb->fastpath_region_queue = NULL;
		}

	if (bb->fastpath_region_marks)
		{
		_aligned_free(bb->fastpath_region_marks);
		bb->fastpath_region_marks = NULL;
		}

	if (bb->fastpath_region_scheduled_counts)
		{
		_aligned_free(bb->fastpath_region_scheduled_counts);
		bb->fastpath_region_scheduled_counts = NULL;
		}

	if (bb->fastpath_region_sizes)
		{
		_aligned_free(bb->fastpath_region_sizes);
		bb->fastpath_region_sizes = NULL;
		}

	if (bb->fastpath_region_min_engage_schedules)
		{
		_aligned_free(bb->fastpath_region_min_engage_schedules);
		bb->fastpath_region_min_engage_schedules = NULL;
		}

	if (bb->fastpath_region_boundary_offsets)
		{
		_aligned_free(bb->fastpath_region_boundary_offsets);
		bb->fastpath_region_boundary_offsets = NULL;
		}

	if (bb->fastpath_region_boundary_nets)
		{
		_aligned_free(bb->fastpath_region_boundary_nets);
		bb->fastpath_region_boundary_nets = NULL;
		}

	if (bb->fastpath_net_boundary_offsets)
		{
		_aligned_free(bb->fastpath_net_boundary_offsets);
		bb->fastpath_net_boundary_offsets = NULL;
		}

	if (bb->fastpath_net_boundary_regions)
		{
		_aligned_free(bb->fastpath_net_boundary_regions);
		bb->fastpath_net_boundary_regions = NULL;
		}

	bb->fastpath_region_count = 0;
	bb->fastpath_region_queue_top = 0;
	bb->fastpath_global_min_engage_schedule = 0;
	bb->fastpath_circuit_enabled = 0;
	bb->fastpath_admissible_gate_count = 0;
	bb->fastpath_admissible_coverage_bp = 0;
	}

void bind_gate_function(Breadboard* bb, uint32_t gate_id, uint8_t type)
	{
	bb->gate_types[gate_id] = type;
	switch(type)
		{
		case GATE_AND:      bb->gate_eval_funcs[gate_id] = &eval_and;      break;
		case GATE_OR:       bb->gate_eval_funcs[gate_id] = &eval_or;       break;
		case GATE_NAND:     bb->gate_eval_funcs[gate_id] = &eval_nand;     break;
		case GATE_NOR:      bb->gate_eval_funcs[gate_id] = &eval_nor;      break;
		case GATE_XOR:      bb->gate_eval_funcs[gate_id] = &eval_xor;      break;
		case GATE_XNOR:     bb->gate_eval_funcs[gate_id] = &eval_xnor;     break;
		case GATE_NOT:      bb->gate_eval_funcs[gate_id] = &eval_not;      break;
		case GATE_TRISTATE: bb->gate_eval_funcs[gate_id] = &eval_tristate; break;
		case GATE_PULLUP:   bb->gate_eval_funcs[gate_id] = &drive_pullup;  break;
		case GATE_PULLDOWN: bb->gate_eval_funcs[gate_id] = &drive_pulldown;break;
		case GATE_DFF_P:    bb->gate_eval_funcs[gate_id] = &eval_dff_p;    break;
		case GATE_DFF_N:    bb->gate_eval_funcs[gate_id] = &eval_dff_n;    break;
		case GATE_DLATCH:   bb->gate_eval_funcs[gate_id] = &eval_dlatch;   break;
		case GATE_DFF_AR:   bb->gate_eval_funcs[gate_id] = &eval_dff_ar;   break;
		case GATE_SRAM:     bb->gate_eval_funcs[gate_id] = &eval_sram;     break;
		default:            bb->gate_eval_funcs[gate_id] = NULL;           break;
		}

	}

int link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count)
	{
	if (bb->pin_top > bb->pin_capacity || count > (bb->pin_capacity - bb->pin_top))
		{
		return -1;
		}

	bb->gate_input_offsets[gate_id] = bb->pin_top;
	bb->gate_input_counts[gate_id] = count;
	for (uint32_t i = 0; i < count; i++)
		{
		bb->pin_array[bb->pin_top++] = inputs[i];
		}

	return 0;
	}

void set_fastpath_mode(Breadboard* bb, uint8_t mode)
	{
	if (!bb)
		{
		return;
		}

	if (mode > FASTPATH_ON)
		{
		mode = FASTPATH_OFF;
		}

	bb->fastpath_mode = mode;
	bb->fastpath_candidate_deltas = 0;
	bb->fastpath_engaged_deltas = 0;
	bb->fastpath_candidate_regions = 0;
	bb->fastpath_engaged_regions = 0;
	bb->fastpath_skip_low_active = 0;
	bb->fastpath_skip_no_region_meets_min = 0;
	bb->fastpath_skip_no_engage_after_boundary = 0;
	bb->fastpath_max_scheduled_gates = 0;
	}

int finalize_fastpath_regions(Breadboard* bb)
	{
	uint32_t gate_count;
	uint32_t net_count;
	uint32_t* driver_of_net;
	uint8_t* eligible;
	uint32_t* bfs_queue;
	uint32_t* region_sizes;
	uint32_t region_count;
	uint32_t admissible_gate_count;
	uint32_t* region_offsets;
	uint32_t* region_order;
	uint32_t* region_write;
	uint32_t* indegree;
	uint32_t* local_queue;
	uint32_t* local_index;
	uint8_t* emitted;
	uint32_t* boundary_counts;
	uint32_t* boundary_offsets;
	uint32_t* boundary_nets;
	uint32_t* net_boundary_counts;
	uint32_t* net_boundary_offsets;
	uint32_t* net_boundary_regions;
	uint32_t* net_boundary_write;
	uint32_t* boundary_mark;
	uint32_t numer;
	uint32_t denom;
	uint32_t base_min_schedule;
	uint32_t total_boundary_nets;
	uint32_t total_net_boundary_entries;
	uint32_t r;

	if (!bb)
		{
		return -1;
		}

	gate_count = bb->gate_count;
	net_count = bb->net_count;
	numer = bb->fastpath_dense_numer ? bb->fastpath_dense_numer : 1u;
	denom = bb->fastpath_dense_denom ? bb->fastpath_dense_denom : 4u;
	base_min_schedule = bb->fastpath_min_region_schedule ? bb->fastpath_min_region_schedule : 1u;
	if (bb->gate_region_ids && gate_count > 0)
		{
		memset(bb->gate_region_ids, 0xFF, gate_count * sizeof(uint32_t));
		}

	free_fastpath_layout(bb);
	if (gate_count == 0 || net_count == 0 || !bb->gate_region_ids)
		{
		return 0;
		}

	driver_of_net = (uint32_t*)malloc(net_count * sizeof(uint32_t));
	eligible = (uint8_t*)malloc(gate_count * sizeof(uint8_t));
	bfs_queue = (uint32_t*)malloc(gate_count * sizeof(uint32_t));
	region_sizes = (uint32_t*)calloc(gate_count, sizeof(uint32_t));
	if (!driver_of_net || !eligible || !bfs_queue || !region_sizes)
		{
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return -1;
		}

	for (uint32_t n = 0; n < net_count; n++)
		{
		driver_of_net[n] = FASTPATH_REGION_NONE;
		}

	for (uint32_t g = 0; g < gate_count; g++)
		{
		eligible[g] = is_fastpath_gate_type(bb->gate_types[g]);
		if (bb->gate_output_nets[g] < net_count && driver_of_net[bb->gate_output_nets[g]] == FASTPATH_REGION_NONE)
			{
			driver_of_net[bb->gate_output_nets[g]] = g;
			}
		}

	region_count = 0;
	admissible_gate_count = 0;
	for (uint32_t g = 0; g < gate_count; g++)
		{
		uint32_t head;
		uint32_t tail;
		if (!eligible[g] || bb->gate_region_ids[g] != FASTPATH_REGION_NONE)
			{
			continue;
			}

		head = 0;
		tail = 0;
		bfs_queue[tail++] = g;
		bb->gate_region_ids[g] = region_count;
		region_sizes[region_count] = 0;

		while (head < tail)
			{
			uint32_t cur = bfs_queue[head++];
			uint32_t offset = bb->gate_input_offsets[cur];
			uint32_t in_count = bb->gate_input_counts[cur];
			uint32_t out_net = bb->gate_output_nets[cur];
			region_sizes[region_count]++;

			for (uint32_t i = 0; i < in_count; i++)
				{
				uint32_t in_net = bb->pin_array[offset + i];
				if (in_net >= net_count)
					{
					continue;
					}

				if (driver_of_net[in_net] != FASTPATH_REGION_NONE)
					{
					uint32_t ng = driver_of_net[in_net];
					if (eligible[ng] && bb->gate_region_ids[ng] == FASTPATH_REGION_NONE)
						{
						bb->gate_region_ids[ng] = region_count;
						bfs_queue[tail++] = ng;
						}
					}
				}

			if (out_net < net_count)
				{
				uint32_t start = bb->net_adj_offsets[out_net];
				uint32_t fanout = bb->net_adj_counts[out_net];
				for (uint32_t i = 0; i < fanout; i++)
					{
					uint32_t ng = bb->adj_array[start + i];
					if (eligible[ng] && bb->gate_region_ids[ng] == FASTPATH_REGION_NONE)
						{
						bb->gate_region_ids[ng] = region_count;
						bfs_queue[tail++] = ng;
						}
					}
				}
			}

		admissible_gate_count += region_sizes[region_count];
		region_count++;
		}

	if (region_count == 0 || admissible_gate_count == 0)
		{
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return 0;
		}

	region_offsets = (uint32_t*)_aligned_malloc(ALIGN_64((region_count + 1) * sizeof(uint32_t)), 64);
	region_order = (uint32_t*)_aligned_malloc(ALIGN_64(admissible_gate_count * sizeof(uint32_t)), 64);
	region_write = (uint32_t*)malloc(region_count * sizeof(uint32_t));
	indegree = (uint32_t*)malloc(admissible_gate_count * sizeof(uint32_t));
	local_queue = (uint32_t*)malloc(admissible_gate_count * sizeof(uint32_t));
	local_index = (uint32_t*)malloc(gate_count * sizeof(uint32_t));
	emitted = (uint8_t*)malloc(admissible_gate_count * sizeof(uint8_t));
	boundary_counts = (uint32_t*)calloc(region_count, sizeof(uint32_t));
	boundary_mark = (uint32_t*)malloc(net_count * sizeof(uint32_t));
	if (!region_offsets || !region_order || !region_write || !indegree || !local_queue || !local_index || !emitted || !boundary_counts || !boundary_mark)
		{
		_aligned_free(region_offsets);
		_aligned_free(region_order);
		free(region_write);
		free(indegree);
		free(local_queue);
		free(local_index);
		free(emitted);
		free(boundary_counts);
		free(boundary_mark);
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return -1;
		}

	region_offsets[0] = 0;
	for (r = 0; r < region_count; r++)
		{
		region_offsets[r + 1] = region_offsets[r] + region_sizes[r];
		region_write[r] = region_offsets[r];
		}

	for (uint32_t g = 0; g < gate_count; g++)
		{
		uint32_t rid = bb->gate_region_ids[g];
		if (rid != FASTPATH_REGION_NONE && rid < region_count)
			{
			region_order[region_write[rid]++] = g;
			}
		}

	for (r = 0; r < region_count; r++)
		{
		uint32_t start = region_offsets[r];
		uint32_t end = region_offsets[r + 1];
		uint32_t region_size = end - start;
		uint32_t qh = 0;
		uint32_t qt = 0;
		uint32_t sorted_count = 0;
		if (region_size == 0)
			{
			continue;
			}

		for (uint32_t i = 0; i < gate_count; i++)
			{
			local_index[i] = FASTPATH_REGION_NONE;
			}

		for (uint32_t i = 0; i < region_size; i++)
			{
			uint32_t gid = region_order[start + i];
			local_index[gid] = i;
			indegree[i] = 0;
			emitted[i] = 0;
			}

		for (uint32_t i = 0; i < region_size; i++)
			{
			uint32_t gid = region_order[start + i];
			uint32_t offset = bb->gate_input_offsets[gid];
			uint32_t in_count = bb->gate_input_counts[gid];
			for (uint32_t j = 0; j < in_count; j++)
				{
				uint32_t in_net = bb->pin_array[offset + j];
				if (in_net >= net_count)
					{
					continue;
					}

				if (driver_of_net[in_net] != FASTPATH_REGION_NONE)
					{
					uint32_t dg = driver_of_net[in_net];
					if (bb->gate_region_ids[dg] == r)
						{
						indegree[i]++;
						}
					}
				}
			}

		for (uint32_t i = 0; i < region_size; i++)
			{
			if (indegree[i] == 0)
				{
				local_queue[qt++] = region_order[start + i];
				}
			}

		while (qh < qt)
			{
			uint32_t gid = local_queue[qh++];
			uint32_t local_idx = local_index[gid];
			uint32_t out_net = bb->gate_output_nets[gid];
			region_order[start + sorted_count++] = gid;
			emitted[local_idx] = 1;
			if (out_net >= net_count)
				{
				continue;
				}

			{
			uint32_t nstart = bb->net_adj_offsets[out_net];
			uint32_t fanout = bb->net_adj_counts[out_net];
			for (uint32_t i = 0; i < fanout; i++)
				{
				uint32_t sink = bb->adj_array[nstart + i];
				if (bb->gate_region_ids[sink] != r)
					{
					continue;
					}

				if (local_index[sink] != FASTPATH_REGION_NONE && indegree[local_index[sink]] > 0)
					{
					indegree[local_index[sink]]--;
					if (indegree[local_index[sink]] == 0)
						{
						local_queue[qt++] = sink;
						}
					}
				}
			}
			}

		if (sorted_count < region_size)
			{
			uint32_t write = start + sorted_count;
			for (uint32_t i = 0; i < region_size; i++)
				{
				if (!emitted[i])
					{
					region_order[write++] = region_order[start + i];
					}
				}
			}
		}

	for (uint32_t n = 0; n < net_count; n++)
		{
		boundary_mark[n] = FASTPATH_REGION_NONE;
		}

	for (uint32_t g = 0; g < gate_count; g++)
		{
		uint32_t rid = bb->gate_region_ids[g];
		uint32_t offset;
		uint32_t in_count;
		uint32_t out_net;
		if (rid == FASTPATH_REGION_NONE || rid >= region_count)
			{
			continue;
			}

		offset = bb->gate_input_offsets[g];
		in_count = bb->gate_input_counts[g];
		out_net = bb->gate_output_nets[g];
		for (uint32_t i = 0; i < in_count; i++)
			{
			uint32_t in_net = bb->pin_array[offset + i];
			uint32_t dg;
			if (in_net >= net_count)
				{
				continue;
				}

			dg = driver_of_net[in_net];
			if (dg == FASTPATH_REGION_NONE || bb->gate_region_ids[dg] != rid)
				{
				if (boundary_mark[in_net] != rid)
					{
					boundary_mark[in_net] = rid;
					boundary_counts[rid]++;
					}
				}
			}

		if (out_net < net_count)
			{
			uint32_t start = bb->net_adj_offsets[out_net];
			uint32_t fanout = bb->net_adj_counts[out_net];
			uint8_t is_boundary = (uint8_t)(fanout == 0);
			for (uint32_t i = 0; i < fanout; i++)
				{
				uint32_t sink = bb->adj_array[start + i];
				if (bb->gate_region_ids[sink] != rid)
					{
					is_boundary = 1;
					break;
					}
				}

			if (is_boundary && boundary_mark[out_net] != rid)
				{
				boundary_mark[out_net] = rid;
				boundary_counts[rid]++;
				}
			}
		}

	boundary_offsets = (uint32_t*)_aligned_malloc(ALIGN_64((region_count + 1) * sizeof(uint32_t)), 64);
	if (!boundary_offsets)
		{
		_aligned_free(region_offsets);
		_aligned_free(region_order);
		free(region_write);
		free(indegree);
		free(local_queue);
		free(local_index);
		free(emitted);
		free(boundary_counts);
		free(boundary_mark);
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return -1;
		}

	boundary_offsets[0] = 0;
	for (r = 0; r < region_count; r++)
		{
		boundary_offsets[r + 1] = boundary_offsets[r] + boundary_counts[r];
		}

	total_boundary_nets = boundary_offsets[region_count];
	boundary_nets = NULL;
	if (total_boundary_nets > 0)
		{
		boundary_nets = (uint32_t*)_aligned_malloc(ALIGN_64(total_boundary_nets * sizeof(uint32_t)), 64);
		if (!boundary_nets)
			{
			_aligned_free(region_offsets);
			_aligned_free(region_order);
			_aligned_free(boundary_offsets);
			free(region_write);
			free(indegree);
			free(local_queue);
			free(local_index);
			free(emitted);
			free(boundary_counts);
			free(boundary_mark);
			free(driver_of_net);
			free(eligible);
			free(bfs_queue);
			free(region_sizes);
			return -1;
			}
		}

	for (r = 0; r < region_count; r++)
		{
		region_write[r] = boundary_offsets[r];
		}

	for (uint32_t n = 0; n < net_count; n++)
		{
		boundary_mark[n] = FASTPATH_REGION_NONE;
		}

	for (uint32_t g = 0; g < gate_count; g++)
		{
		uint32_t rid = bb->gate_region_ids[g];
		uint32_t offset;
		uint32_t in_count;
		uint32_t out_net;
		if (rid == FASTPATH_REGION_NONE || rid >= region_count)
			{
			continue;
			}

		offset = bb->gate_input_offsets[g];
		in_count = bb->gate_input_counts[g];
		out_net = bb->gate_output_nets[g];
		for (uint32_t i = 0; i < in_count; i++)
			{
			uint32_t in_net = bb->pin_array[offset + i];
			uint32_t dg;
			if (in_net >= net_count)
				{
				continue;
				}

			dg = driver_of_net[in_net];
			if ((dg == FASTPATH_REGION_NONE || bb->gate_region_ids[dg] != rid) && boundary_mark[in_net] != rid)
				{
				boundary_mark[in_net] = rid;
				if (boundary_nets)
					{
					boundary_nets[region_write[rid]++] = in_net;
					}
				}
			}

		if (out_net < net_count)
			{
			uint32_t start = bb->net_adj_offsets[out_net];
			uint32_t fanout = bb->net_adj_counts[out_net];
			uint8_t is_boundary = (uint8_t)(fanout == 0);
			for (uint32_t i = 0; i < fanout; i++)
				{
				uint32_t sink = bb->adj_array[start + i];
				if (bb->gate_region_ids[sink] != rid)
					{
					is_boundary = 1;
					break;
					}
				}

			if (is_boundary && boundary_mark[out_net] != rid)
				{
				boundary_mark[out_net] = rid;
				if (boundary_nets)
					{
					boundary_nets[region_write[rid]++] = out_net;
					}
				}
			}
		}

	net_boundary_counts = (uint32_t*)calloc(net_count, sizeof(uint32_t));
	net_boundary_offsets = (uint32_t*)_aligned_malloc(ALIGN_64((net_count + 1) * sizeof(uint32_t)), 64);
	if (!net_boundary_counts || !net_boundary_offsets)
		{
		_aligned_free(region_offsets);
		_aligned_free(region_order);
		_aligned_free(boundary_offsets);
		_aligned_free(boundary_nets);
		_aligned_free(net_boundary_offsets);
		free(net_boundary_counts);
		free(region_write);
		free(indegree);
		free(local_queue);
		free(local_index);
		free(emitted);
		free(boundary_counts);
		free(boundary_mark);
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return -1;
		}

	for (r = 0; r < region_count; r++)
		{
		for (uint32_t i = boundary_offsets[r]; i < boundary_offsets[r + 1]; i++)
			{
			if (boundary_nets)
				{
				net_boundary_counts[boundary_nets[i]]++;
				}
			}
		}

	net_boundary_offsets[0] = 0;
	for (uint32_t n = 0; n < net_count; n++)
		{
		net_boundary_offsets[n + 1] = net_boundary_offsets[n] + net_boundary_counts[n];
		}

	total_net_boundary_entries = net_boundary_offsets[net_count];
	net_boundary_regions = NULL;
	if (total_net_boundary_entries > 0)
		{
		net_boundary_regions = (uint32_t*)_aligned_malloc(ALIGN_64(total_net_boundary_entries * sizeof(uint32_t)), 64);
		if (!net_boundary_regions)
			{
			_aligned_free(region_offsets);
			_aligned_free(region_order);
			_aligned_free(boundary_offsets);
			_aligned_free(boundary_nets);
			_aligned_free(net_boundary_offsets);
			free(net_boundary_counts);
			free(region_write);
			free(indegree);
			free(local_queue);
			free(local_index);
			free(emitted);
			free(boundary_counts);
			free(boundary_mark);
			free(driver_of_net);
			free(eligible);
			free(bfs_queue);
			free(region_sizes);
			return -1;
			}
		}

	net_boundary_write = (uint32_t*)malloc(net_count * sizeof(uint32_t));
	if (!net_boundary_write)
		{
		_aligned_free(region_offsets);
		_aligned_free(region_order);
		_aligned_free(boundary_offsets);
		_aligned_free(boundary_nets);
		_aligned_free(net_boundary_offsets);
		_aligned_free(net_boundary_regions);
		free(net_boundary_counts);
		free(region_write);
		free(indegree);
		free(local_queue);
		free(local_index);
		free(emitted);
		free(boundary_counts);
		free(boundary_mark);
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return -1;
		}

	for (uint32_t n = 0; n < net_count; n++)
		{
		net_boundary_write[n] = net_boundary_offsets[n];
		}

	for (r = 0; r < region_count; r++)
		{
		for (uint32_t i = boundary_offsets[r]; i < boundary_offsets[r + 1]; i++)
			{
			uint32_t n = boundary_nets ? boundary_nets[i] : 0;
			if (net_boundary_regions)
				{
				net_boundary_regions[net_boundary_write[n]++] = r;
				}
			}
		}

	bb->fastpath_region_offsets = region_offsets;
	bb->fastpath_region_order = region_order;
	bb->fastpath_region_boundary_offsets = boundary_offsets;
	bb->fastpath_region_boundary_nets = boundary_nets;
	bb->fastpath_net_boundary_offsets = net_boundary_offsets;
	bb->fastpath_net_boundary_regions = net_boundary_regions;
	bb->fastpath_region_queue = (uint32_t*)_aligned_malloc(ALIGN_64(region_count * sizeof(uint32_t)), 64);
	bb->fastpath_region_marks = (uint32_t*)_aligned_malloc(ALIGN_64(region_count * sizeof(uint32_t)), 64);
	bb->fastpath_region_scheduled_counts = (uint32_t*)_aligned_malloc(ALIGN_64(region_count * sizeof(uint32_t)), 64);
	bb->fastpath_region_sizes = (uint32_t*)_aligned_malloc(ALIGN_64(region_count * sizeof(uint32_t)), 64);
	bb->fastpath_region_min_engage_schedules = (uint32_t*)_aligned_malloc(ALIGN_64(region_count * sizeof(uint32_t)), 64);
	if (!bb->fastpath_region_queue || !bb->fastpath_region_marks || !bb->fastpath_region_scheduled_counts || !bb->fastpath_region_sizes || !bb->fastpath_region_min_engage_schedules)
		{
		free_fastpath_layout(bb);
		free(net_boundary_write);
		free(net_boundary_counts);
		free(region_write);
		free(indegree);
		free(local_queue);
		free(local_index);
		free(emitted);
		free(boundary_counts);
		free(boundary_mark);
		free(driver_of_net);
		free(eligible);
		free(bfs_queue);
		free(region_sizes);
		return -1;
		}

	memset(bb->fastpath_region_queue, 0, region_count * sizeof(uint32_t));
	memset(bb->fastpath_region_marks, 0, region_count * sizeof(uint32_t));
	memset(bb->fastpath_region_scheduled_counts, 0, region_count * sizeof(uint32_t));
	{
	uint32_t min_engage_schedule = UINT32_MAX;
	for (r = 0; r < region_count; r++)
		{
		uint32_t region_size = region_sizes[r];
		uint32_t density_min = (uint32_t)(((uint64_t)region_size * (uint64_t)numer + (uint64_t)denom - 1u) / (uint64_t)denom);
		uint32_t region_min = base_min_schedule;
		if (density_min > region_min)
			{
			region_min = density_min;
			}

		if (region_min > region_size)
			{
			region_min = region_size;
			}

		bb->fastpath_region_sizes[r] = region_size;
		bb->fastpath_region_min_engage_schedules[r] = region_min;
		if (region_min < min_engage_schedule)
			{
			min_engage_schedule = region_min;
			}
		}

	bb->fastpath_global_min_engage_schedule = (min_engage_schedule == UINT32_MAX) ? 0 : min_engage_schedule;
	}
	bb->fastpath_region_count = region_count;
	bb->fastpath_region_queue_top = 0;
	bb->fastpath_admissible_gate_count = admissible_gate_count;
	bb->fastpath_admissible_coverage_bp = gate_count > 0
		? (uint32_t)(((uint64_t)admissible_gate_count * 10000u) / gate_count)
		: 0;
	bb->fastpath_circuit_enabled = (uint8_t)(region_count > 0);

	free(net_boundary_write);
	free(net_boundary_counts);
	free(region_write);
	free(indegree);
	free(local_queue);
	free(local_index);
	free(emitted);
	free(boundary_counts);
	free(boundary_mark);
	free(driver_of_net);
	free(eligible);
	free(bfs_queue);
	free(region_sizes);
	return 0;
	}
