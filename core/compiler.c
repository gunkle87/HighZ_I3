#include "../includes/highz.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

int init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count)
	{
	uint32_t packed_net_bytes = (net_count + 1) >> 1;
	memset(bb, 0, sizeof(Breadboard));

	bb->net_count = net_count;
	bb->gate_count = gate_count;

	bb->net_matrix = (uint8_t*)calloc(packed_net_bytes, sizeof(uint8_t));
	
	bb->net_matrix_physical = (uint8_t*)malloc(net_count * sizeof(uint8_t));
	bb->net_dirty = (uint8_t*)calloc(net_count, sizeof(uint8_t));
	bb->dirty_nets = (uint32_t*)malloc(net_count * sizeof(uint32_t));

	bb->net_adj_offsets = (uint32_t*)calloc(net_count, sizeof(uint32_t));
	bb->net_adj_counts = (uint32_t*)calloc(net_count, sizeof(uint32_t));
	
	bb->gate_matrix = (Gate*)malloc(gate_count * sizeof(Gate));
	bb->pin_array = (uint32_t*)malloc(pin_count * sizeof(uint32_t));
	bb->adj_array = (uint32_t*)malloc(adj_count * sizeof(uint32_t));

	bb->current_stack = (uint32_t*)malloc(gate_count * sizeof(uint32_t));
	bb->next_stack = (uint32_t*)malloc(gate_count * sizeof(uint32_t));

	if ((packed_net_bytes > 0 && bb->net_matrix == NULL) ||
		(net_count > 0 && (bb->net_matrix_physical == NULL || bb->net_dirty == NULL || bb->dirty_nets == NULL ||
						   bb->net_adj_offsets == NULL || bb->net_adj_counts == NULL)) ||
		(gate_count > 0 && (bb->gate_matrix == NULL || bb->current_stack == NULL || bb->next_stack == NULL)) ||
		(pin_count > 0 && bb->pin_array == NULL) ||
		(adj_count > 0 && bb->adj_array == NULL))
		{
		destroy_breadboard(bb);
		return -1;
		}
	
	bb->pin_top = 0;
	bb->pin_capacity = pin_count;
	bb->dirty_top = 0;
	bb->current_top = 0;
	bb->next_top = 0;
	bb->current_tick_id = 0;
	bb->total_delta_cycles = 0;
	bb->total_gate_evals = 0;

	memset(bb->net_matrix, 0, packed_net_bytes);
	for (uint32_t i = 0; i < net_count; i++)
		{
		bb->net_matrix_physical[i] = STATE_UNINIT;
		}

	for (uint32_t i = 0; i < gate_count; i++)
		{
		bb->gate_matrix[i].last_touch = UINT32_MAX;
		bb->gate_matrix[i].last_state = STATE_UNINIT;
		}

	return 0;
	}

void destroy_breadboard(Breadboard* bb)
	{
	free(bb->net_matrix);
	free(bb->net_matrix_physical);
	free(bb->net_dirty);
	free(bb->dirty_nets);
	free(bb->net_adj_offsets);
	free(bb->net_adj_counts);
	free(bb->gate_matrix);
	free(bb->pin_array);
	free(bb->adj_array);
	free(bb->current_stack);
	free(bb->next_stack);
	}
