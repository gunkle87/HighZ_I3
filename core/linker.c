#include "../includes/highz.h"
#include "primitives.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define FASTPATH_MIN_REGION_SIZE 8u
#define FASTPATH_MAX_BOUNDARY_RATIO_PCT 40u
#define FASTPATH_MIN_ADMISSIBLE_COVERAGE_BP 3500u
#define FASTPATH_MIN_ADMISSIBLE_GATES 512u
#define FASTPATH_MIN_ADMISSIBLE_REGION_COUNT 1u
#define FASTPATH_MAX_MIN_REGION_SIZE_FOR_ENABLE 512u
#define FASTPATH_REGION_ADMISSIBLE_FLAG 0x80000000u
#define FASTPATH_REGION_MARK_MASK 0x3FFFFFFFu

static int is_sequential_type(uint8_t type)
	{
	return (type == GATE_DFF_P || type == GATE_DFF_N || type == GATE_DLATCH || type == GATE_DFF_AR || type == GATE_SRAM);
	}

static int is_fastpath_gate_type(uint8_t type)
	{
	return (type == GATE_AND || type == GATE_OR || type == GATE_NAND || type == GATE_NOR || type == GATE_XOR || type == GATE_XNOR || type == GATE_NOT || type == GATE_PULLUP || type == GATE_PULLDOWN);
	}

static uint32_t dsu_find(uint32_t* parent, uint32_t x)
	{
	while (parent[x] != x)
		{
		parent[x] = parent[parent[x]];
		x = parent[x];
		}

	return x;
	}

static void dsu_union(uint32_t* parent, uint8_t* rank, uint32_t a, uint32_t b)
	{
	uint32_t ra = dsu_find(parent, a);
	uint32_t rb = dsu_find(parent, b);
	if (ra == rb)
		{
		return;
		}

	if (rank[ra] < rank[rb])
		{
		parent[ra] = rb;
		}
	else if (rank[ra] > rank[rb])
		{
		parent[rb] = ra;
		}
	else
		{
		parent[rb] = ra;
		rank[ra]++;
		}
	}

static inline uint8_t is_strong_binary_state(uint8_t state)
	{
	return (uint8_t)(state == STATE_S_LOW || state == STATE_S_HIGH);
	}

static inline int is_internal_input_net(Breadboard* bb, uint32_t region_id, uint32_t net_id, const uint32_t* net_owner)
	{
	uint32_t owner = net_owner[net_id];
	if (owner == UINT32_MAX || owner == 0)
		{
		return 0;
		}

	owner--;
	return (owner < bb->gate_count && bb->gate_region_ids[owner] == region_id);
	}

static void clear_fastpath_regions(Breadboard* bb)
	{
	bb->fastpath_region_count = 0;
	bb->fastpath_region_queue_top = 0;
	bb->fastpath_boundary_stale = 0;
	bb->fastpath_circuit_enabled = 0;
	bb->fastpath_admissible_gate_count = 0;
	bb->fastpath_admissible_coverage_bp = 0;
	bb->fastpath_admissible_region_count = 0;
	bb->fastpath_min_admissible_region_size = 0;
	bb->fastpath_candidate_deltas = 0;
	bb->fastpath_engaged_deltas = 0;
	bb->fastpath_engaged_regions = 0;

	if (bb->fastpath_region_offsets)
		{
		free(bb->fastpath_region_offsets);
		bb->fastpath_region_offsets = NULL;
		}

	if (bb->fastpath_region_order)
		{
		free(bb->fastpath_region_order);
		bb->fastpath_region_order = NULL;
		}

	if (bb->fastpath_region_queue)
		{
		free(bb->fastpath_region_queue);
		bb->fastpath_region_queue = NULL;
		}

	if (bb->fastpath_region_marks)
		{
		free(bb->fastpath_region_marks);
		bb->fastpath_region_marks = NULL;
		}

	if (bb->fastpath_region_scheduled_counts)
		{
		free(bb->fastpath_region_scheduled_counts);
		bb->fastpath_region_scheduled_counts = NULL;
		}

	if (bb->fastpath_region_nonbinary_counts)
		{
		free(bb->fastpath_region_nonbinary_counts);
		bb->fastpath_region_nonbinary_counts = NULL;
		}

	if (bb->fastpath_region_boundary_offsets)
		{
		free(bb->fastpath_region_boundary_offsets);
		bb->fastpath_region_boundary_offsets = NULL;
		}

	if (bb->fastpath_region_boundary_nets)
		{
		free(bb->fastpath_region_boundary_nets);
		bb->fastpath_region_boundary_nets = NULL;
		}

	if (bb->fastpath_net_boundary_offsets)
		{
		free(bb->fastpath_net_boundary_offsets);
		bb->fastpath_net_boundary_offsets = NULL;
		}

	if (bb->fastpath_net_boundary_regions)
		{
		free(bb->fastpath_net_boundary_regions);
		bb->fastpath_net_boundary_regions = NULL;
		}

	if (bb->gate_region_ids)
		{
		for (uint32_t i = 0; i < bb->gate_count; i++)
			{
			bb->gate_region_ids[i] = UINT32_MAX;
			}

		}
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

	if (!bb->fastpath_circuit_enabled && mode != FASTPATH_OFF)
		{
		bb->fastpath_mode = FASTPATH_OFF;
		}
	else
		{
		bb->fastpath_mode = mode;
		}
	}

int finalize_fastpath_regions(Breadboard* bb)
	{
	uint8_t* eligible = NULL;
	uint32_t* eligible_driver_count = NULL;
	uint32_t* succ_counts = NULL;
	uint32_t* succ_offsets = NULL;
	uint32_t* succ_list = NULL;
	uint32_t* parent = NULL;
	uint8_t* rank = NULL;
	uint32_t* root_to_region = NULL;
	uint32_t* region_sizes = NULL;
	uint32_t* region_offsets = NULL;
	uint32_t* region_cursor = NULL;
	uint32_t* region_members = NULL;
	uint32_t* indegree = NULL;
	uint32_t* queue = NULL;
	uint32_t* topo_temp = NULL;
	uint32_t* net_owner = NULL;
	uint32_t* net_seen_epoch = NULL;
	uint32_t* region_boundary_counts = NULL;
	uint32_t* net_boundary_region_counts = NULL;
	uint32_t* region_boundary_cursor = NULL;
	uint32_t* net_boundary_cursor = NULL;
	uint32_t eligible_count = 0;
	uint32_t region_count = 0;
	uint32_t total_edges = 0;
	uint32_t total_boundary_pairs = 0;
	uint32_t admissible_gate_count = 0;
	uint32_t admissible_region_count = 0;
	uint32_t min_admissible_region_size = UINT32_MAX;
	uint32_t epoch = 1;
	int status = 0;

	if (!bb || bb->gate_count == 0 || bb->net_count == 0)
		{
		clear_fastpath_regions(bb);
		return 0;
		}

	clear_fastpath_regions(bb);

	eligible = (uint8_t*)calloc(bb->gate_count, sizeof(uint8_t));
	eligible_driver_count = (uint32_t*)calloc(bb->net_count, sizeof(uint32_t));
	succ_counts = (uint32_t*)calloc(bb->gate_count, sizeof(uint32_t));
	parent = (uint32_t*)malloc(bb->gate_count * sizeof(uint32_t));
	rank = (uint8_t*)calloc(bb->gate_count, sizeof(uint8_t));
	root_to_region = (uint32_t*)malloc(bb->gate_count * sizeof(uint32_t));
	region_sizes = (uint32_t*)calloc(bb->gate_count, sizeof(uint32_t));
	indegree = (uint32_t*)calloc(bb->gate_count, sizeof(uint32_t));
	queue = (uint32_t*)malloc(bb->gate_count * sizeof(uint32_t));
	topo_temp = (uint32_t*)malloc(bb->gate_count * sizeof(uint32_t));
	net_owner = (uint32_t*)malloc(bb->net_count * sizeof(uint32_t));
	net_seen_epoch = (uint32_t*)calloc(bb->net_count, sizeof(uint32_t));
	net_boundary_region_counts = (uint32_t*)calloc(bb->net_count, sizeof(uint32_t));
	if (!eligible || !eligible_driver_count || !succ_counts || !parent || !rank || !root_to_region || !region_sizes || !indegree || !queue || !topo_temp || !net_owner || !net_seen_epoch || !net_boundary_region_counts)
		{
		status = -1;
		goto cleanup;
		}

	for (uint32_t i = 0; i < bb->gate_count; i++)
		{
		root_to_region[i] = UINT32_MAX;
		parent[i] = i;
		}

	for (uint32_t n = 0; n < bb->net_count; n++)
		{
		net_owner[n] = UINT32_MAX;
		}

	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		uint32_t out = bb->gate_output_nets[g];
		if (out < bb->net_count)
			{
			if (net_owner[out] == UINT32_MAX)
				{
				net_owner[out] = g + 1;
				}
			else
				{
				net_owner[out] = 0;
				}
			}

		uint8_t type = bb->gate_types[g];
		if (!is_sequential_type(type) && is_fastpath_gate_type(type) && out < bb->net_count)
			{
			eligible[g] = 1;
			eligible_driver_count[out]++;
			}
		}

	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		if (!eligible[g])
			{
			continue;
			}

		if (eligible_driver_count[bb->gate_output_nets[g]] != 1)
			{
			eligible[g] = 0;
			continue;
			}

		eligible_count++;
		}

	if (eligible_count == 0)
		{
		goto cleanup;
		}

	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		if (!eligible[g])
			{
			continue;
			}

		uint32_t out_net = bb->gate_output_nets[g];
		uint32_t start = bb->net_adj_offsets[out_net];
		uint32_t count = bb->net_adj_counts[out_net];
		for (uint32_t i = 0; i < count; i++)
			{
			uint32_t down = bb->adj_array[start + i];
			if (down < bb->gate_count && eligible[down])
				{
				succ_counts[g]++;
				total_edges++;
				dsu_union(parent, rank, g, down);
				}
			}
		}

	succ_offsets = (uint32_t*)malloc((bb->gate_count + 1) * sizeof(uint32_t));
	if (!succ_offsets)
		{
		status = -1;
		goto cleanup;
		}

	succ_offsets[0] = 0;
	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		succ_offsets[g + 1] = succ_offsets[g] + succ_counts[g];
		}

	succ_list = (uint32_t*)malloc((total_edges > 0 ? total_edges : 1) * sizeof(uint32_t));
	if (!succ_list)
		{
		status = -1;
		goto cleanup;
		}

	memset(succ_counts, 0, bb->gate_count * sizeof(uint32_t));
	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		if (!eligible[g])
			{
			continue;
			}

		uint32_t out_net = bb->gate_output_nets[g];
		uint32_t start = bb->net_adj_offsets[out_net];
		uint32_t count = bb->net_adj_counts[out_net];
		for (uint32_t i = 0; i < count; i++)
			{
			uint32_t down = bb->adj_array[start + i];
			if (down < bb->gate_count && eligible[down])
				{
				uint32_t pos = succ_offsets[g] + succ_counts[g]++;
				succ_list[pos] = down;
				}
			}
		}

	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		if (!eligible[g])
			{
			continue;
			}

		uint32_t root = dsu_find(parent, g);
		uint32_t rid = root_to_region[root];
		if (rid == UINT32_MAX)
			{
			rid = region_count++;
			root_to_region[root] = rid;
			}

		bb->gate_region_ids[g] = rid;
		region_sizes[rid]++;
		}

	if (region_count == 0)
		{
		goto cleanup;
		}

	region_offsets = (uint32_t*)malloc((region_count + 1) * sizeof(uint32_t));
	region_cursor = (uint32_t*)malloc(region_count * sizeof(uint32_t));
	region_members = (uint32_t*)malloc(eligible_count * sizeof(uint32_t));
	if (!region_offsets || !region_cursor || !region_members)
		{
		status = -1;
		goto cleanup;
		}

	region_offsets[0] = 0;
	for (uint32_t r = 0; r < region_count; r++)
		{
		region_offsets[r + 1] = region_offsets[r] + region_sizes[r];
		region_cursor[r] = region_offsets[r];
		}

	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		uint32_t rid = bb->gate_region_ids[g];
		if (rid != UINT32_MAX)
			{
			region_members[region_cursor[rid]++] = g;
			}
		}

	for (uint32_t g = 0; g < bb->gate_count; g++)
		{
		uint32_t rid = bb->gate_region_ids[g];
		if (rid == UINT32_MAX)
			{
			continue;
			}

		for (uint32_t e = succ_offsets[g]; e < succ_offsets[g + 1]; e++)
			{
			uint32_t down = succ_list[e];
			if (bb->gate_region_ids[down] == rid)
				{
				indegree[down]++;
				}
			}
		}

	bb->fastpath_region_offsets = (uint32_t*)malloc((region_count + 1) * sizeof(uint32_t));
	bb->fastpath_region_order = (uint32_t*)malloc(eligible_count * sizeof(uint32_t));
	bb->fastpath_region_queue = (uint32_t*)malloc(region_count * sizeof(uint32_t));
	bb->fastpath_region_marks = (uint32_t*)calloc(region_count, sizeof(uint32_t));
	bb->fastpath_region_scheduled_counts = (uint32_t*)calloc(region_count, sizeof(uint32_t));
	bb->fastpath_region_nonbinary_counts = (uint32_t*)calloc(region_count, sizeof(uint32_t));
	if (!bb->fastpath_region_offsets || !bb->fastpath_region_order || !bb->fastpath_region_queue || !bb->fastpath_region_marks || !bb->fastpath_region_scheduled_counts || !bb->fastpath_region_nonbinary_counts)
		{
		status = -1;
		goto cleanup;
		}

	bb->fastpath_region_offsets[0] = 0;
	for (uint32_t r = 0; r < region_count; r++)
		{
		uint32_t q_head = 0;
		uint32_t q_tail = 0;
		uint32_t topo_count = 0;
		uint32_t start = region_offsets[r];
		uint32_t end = region_offsets[r + 1];
		uint32_t base = bb->fastpath_region_offsets[r];

		for (uint32_t i = start; i < end; i++)
			{
			uint32_t g = region_members[i];
			if (indegree[g] == 0)
				{
				queue[q_tail++] = g;
				}
			}

		while (q_head < q_tail)
			{
			uint32_t g = queue[q_head++];
			topo_temp[topo_count++] = g;
			for (uint32_t e = succ_offsets[g]; e < succ_offsets[g + 1]; e++)
				{
				uint32_t down = succ_list[e];
				if (bb->gate_region_ids[down] == r)
					{
					if (indegree[down] > 0)
						{
						indegree[down]--;
						if (indegree[down] == 0)
							{
							queue[q_tail++] = down;
							}
						}
					}
				}
			}

		if (topo_count != (end - start))
			{
			status = -1;
			goto cleanup;
			}

		for (uint32_t i = 0; i < topo_count; i++)
			{
			bb->fastpath_region_order[base + i] = topo_temp[i];
			}

		bb->fastpath_region_offsets[r + 1] = base + topo_count;
		}

	region_boundary_counts = (uint32_t*)calloc(region_count, sizeof(uint32_t));
	if (!region_boundary_counts)
		{
		status = -1;
		goto cleanup;
		}

	for (uint32_t r = 0; r < region_count; r++)
		{
		epoch++;
		if (epoch == 0)
			{
			memset(net_seen_epoch, 0, bb->net_count * sizeof(uint32_t));
			epoch = 1;
			}

		for (uint32_t i = region_offsets[r]; i < region_offsets[r + 1]; i++)
			{
			uint32_t g = region_members[i];
			uint32_t offset = bb->gate_input_offsets[g];
			uint32_t count = bb->gate_input_counts[g];
			for (uint32_t p = 0; p < count; p++)
				{
				uint32_t net = bb->pin_array[offset + p];
				if (net >= bb->net_count || is_internal_input_net(bb, r, net, net_owner))
					{
					continue;
					}

				if (net_seen_epoch[net] != epoch)
					{
					net_seen_epoch[net] = epoch;
					region_boundary_counts[r]++;
					net_boundary_region_counts[net]++;
					}
				}
			}

		total_boundary_pairs += region_boundary_counts[r];
		}

	bb->fastpath_region_boundary_offsets = (uint32_t*)malloc((region_count + 1) * sizeof(uint32_t));
	bb->fastpath_net_boundary_offsets = (uint32_t*)malloc((bb->net_count + 1) * sizeof(uint32_t));
	bb->fastpath_region_boundary_nets = (uint32_t*)malloc((total_boundary_pairs > 0 ? total_boundary_pairs : 1) * sizeof(uint32_t));
	bb->fastpath_net_boundary_regions = (uint32_t*)malloc((total_boundary_pairs > 0 ? total_boundary_pairs : 1) * sizeof(uint32_t));
	if (!bb->fastpath_region_boundary_offsets || !bb->fastpath_net_boundary_offsets || (total_boundary_pairs > 0 && (!bb->fastpath_region_boundary_nets || !bb->fastpath_net_boundary_regions)))
		{
		status = -1;
		goto cleanup;
		}

	bb->fastpath_region_boundary_offsets[0] = 0;
	for (uint32_t r = 0; r < region_count; r++)
		{
		bb->fastpath_region_boundary_offsets[r + 1] = bb->fastpath_region_boundary_offsets[r] + region_boundary_counts[r];
		}

	bb->fastpath_net_boundary_offsets[0] = 0;
	for (uint32_t n = 0; n < bb->net_count; n++)
		{
		bb->fastpath_net_boundary_offsets[n + 1] = bb->fastpath_net_boundary_offsets[n] + net_boundary_region_counts[n];
		}

	region_boundary_cursor = (uint32_t*)malloc(region_count * sizeof(uint32_t));
	net_boundary_cursor = (uint32_t*)malloc(bb->net_count * sizeof(uint32_t));
	if (!region_boundary_cursor || !net_boundary_cursor)
		{
		status = -1;
		goto cleanup;
		}

	for (uint32_t r = 0; r < region_count; r++)
		{
		region_boundary_cursor[r] = bb->fastpath_region_boundary_offsets[r];
		}

	for (uint32_t n = 0; n < bb->net_count; n++)
		{
		net_boundary_cursor[n] = bb->fastpath_net_boundary_offsets[n];
		}

	memset(net_seen_epoch, 0, bb->net_count * sizeof(uint32_t));
	epoch = 1;
	for (uint32_t r = 0; r < region_count; r++)
		{
		epoch++;
		if (epoch == 0)
			{
			memset(net_seen_epoch, 0, bb->net_count * sizeof(uint32_t));
			epoch = 1;
			}

		for (uint32_t i = region_offsets[r]; i < region_offsets[r + 1]; i++)
			{
			uint32_t g = region_members[i];
			uint32_t offset = bb->gate_input_offsets[g];
			uint32_t count = bb->gate_input_counts[g];
			for (uint32_t p = 0; p < count; p++)
				{
				uint32_t net = bb->pin_array[offset + p];
				if (net >= bb->net_count || is_internal_input_net(bb, r, net, net_owner))
					{
					continue;
					}

				if (net_seen_epoch[net] != epoch)
					{
					uint32_t rpos = region_boundary_cursor[r]++;
					uint32_t npos = net_boundary_cursor[net]++;
					net_seen_epoch[net] = epoch;
					bb->fastpath_region_boundary_nets[rpos] = net;
					bb->fastpath_net_boundary_regions[npos] = r;
					}
				}
			}
		}

	for (uint32_t r = 0; r < region_count; r++)
		{
		uint32_t count = 0;
		uint32_t region_size = bb->fastpath_region_offsets[r + 1] - bb->fastpath_region_offsets[r];
		uint32_t boundary_count = bb->fastpath_region_boundary_offsets[r + 1] - bb->fastpath_region_boundary_offsets[r];
		uint8_t admissible = 0;
		for (uint32_t i = bb->fastpath_region_boundary_offsets[r]; i < bb->fastpath_region_boundary_offsets[r + 1]; i++)
			{
			uint32_t net = bb->fastpath_region_boundary_nets[i];
			if (!is_strong_binary_state(bb->net_melt[net].physical))
				{
				count++;
				}
			}

		bb->fastpath_region_nonbinary_counts[r] = count;
		bb->fastpath_region_scheduled_counts[r] = 0;
		if (region_size >= FASTPATH_MIN_REGION_SIZE)
			{
			admissible = (uint8_t)(((uint64_t)boundary_count * 100u) <= ((uint64_t)region_size * FASTPATH_MAX_BOUNDARY_RATIO_PCT));
			}

		if (admissible)
			{
			bb->fastpath_region_marks[r] = (bb->fastpath_region_marks[r] & FASTPATH_REGION_MARK_MASK) | FASTPATH_REGION_ADMISSIBLE_FLAG;
			admissible_gate_count += region_size;
			admissible_region_count++;
			if (region_size < min_admissible_region_size)
				{
				min_admissible_region_size = region_size;
				}
			}
		else
			{
			bb->fastpath_region_marks[r] &= FASTPATH_REGION_MARK_MASK;
			}
		}

	bb->fastpath_region_queue_top = 0;
	bb->fastpath_region_count = region_count;
	bb->fastpath_boundary_stale = 0;
	bb->fastpath_admissible_gate_count = admissible_gate_count;
	bb->fastpath_admissible_coverage_bp = (bb->gate_count > 0) ? (uint32_t)(((uint64_t)admissible_gate_count * 10000u) / bb->gate_count) : 0u;
	bb->fastpath_admissible_region_count = admissible_region_count;
	bb->fastpath_min_admissible_region_size = (min_admissible_region_size == UINT32_MAX) ? 0u : min_admissible_region_size;
	bb->fastpath_circuit_enabled = (uint8_t)(
		bb->fastpath_admissible_coverage_bp >= FASTPATH_MIN_ADMISSIBLE_COVERAGE_BP &&
		admissible_gate_count >= FASTPATH_MIN_ADMISSIBLE_GATES &&
		admissible_region_count >= FASTPATH_MIN_ADMISSIBLE_REGION_COUNT &&
		bb->fastpath_min_admissible_region_size <= FASTPATH_MAX_MIN_REGION_SIZE_FOR_ENABLE);

cleanup:
	if (eligible) free(eligible);
	if (eligible_driver_count) free(eligible_driver_count);
	if (succ_counts) free(succ_counts);
	if (succ_offsets) free(succ_offsets);
	if (succ_list) free(succ_list);
	if (parent) free(parent);
	if (rank) free(rank);
	if (root_to_region) free(root_to_region);
	if (region_sizes) free(region_sizes);
	if (region_offsets) free(region_offsets);
	if (region_cursor) free(region_cursor);
	if (region_members) free(region_members);
	if (indegree) free(indegree);
	if (queue) free(queue);
	if (topo_temp) free(topo_temp);
	if (net_owner) free(net_owner);
	if (net_seen_epoch) free(net_seen_epoch);
	if (region_boundary_counts) free(region_boundary_counts);
	if (net_boundary_region_counts) free(net_boundary_region_counts);
	if (region_boundary_cursor) free(region_boundary_cursor);
	if (net_boundary_cursor) free(net_boundary_cursor);

	if (status != 0)
		{
		clear_fastpath_regions(bb);
		}

	return status;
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
		case GATE_PULLUP:   bb->gate_eval_funcs[gate_id] = &drive_pullup;   break;
		case GATE_PULLDOWN: bb->gate_eval_funcs[gate_id] = &drive_pulldown; break;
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
