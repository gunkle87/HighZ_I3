#include <stdint.h>
#include <stdio.h>
#include "../includes/highz.h"

int main(void)
	{
	Breadboard bb;
	uint32_t gate0_input[1] = { 2 };
	uint32_t gate1_input[1] = { 0 };
	uint32_t gate2_input[1] = { 1 };

	if (init_breadboard(&bb, 3, 3, 3, 3) != 0)
		{
		fprintf(stderr, "init_breadboard failed\n");
		return 1;
		}

	bb.gate_matrix[0].output_net = 0;
	bb.gate_matrix[1].output_net = 1;
	bb.gate_matrix[2].output_net = 2;

	bind_gate_function(&bb.gate_matrix[0], GATE_NOT);
	bind_gate_function(&bb.gate_matrix[1], GATE_NOT);
	bind_gate_function(&bb.gate_matrix[2], GATE_NOT);

	if (link_pins(&bb, 0, gate0_input, 1) != 0)
		{
		fprintf(stderr, "link_pins failed for gate 0\n");
		destroy_breadboard(&bb);
		return 1;
		}

	if (link_pins(&bb, 1, gate1_input, 1) != 0)
		{
		fprintf(stderr, "link_pins failed for gate 1\n");
		destroy_breadboard(&bb);
		return 1;
		}

	if (link_pins(&bb, 2, gate2_input, 1) != 0)
		{
		fprintf(stderr, "link_pins failed for gate 2\n");
		destroy_breadboard(&bb);
		return 1;
		}

	bb.adj_array[0] = 1;
	bb.adj_array[1] = 2;
	bb.adj_array[2] = 0;
	bb.net_adj_offsets[0] = 0;
	bb.net_adj_offsets[1] = 1;
	bb.net_adj_offsets[2] = 2;
	bb.net_adj_counts[0] = 1;
	bb.net_adj_counts[1] = 1;
	bb.net_adj_counts[2] = 1;

	bb.net_matrix_physical[0] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 1;

	for (uint32_t i = 0; i < 10; i++)
		{
		step_delta(&bb);
		printf("delta %u: n0=%u n1=%u n2=%u\n",
			i + 1,
			bb.net_matrix_physical[0],
			bb.net_matrix_physical[1],
			bb.net_matrix_physical[2]);
		}

	destroy_breadboard(&bb);
	return 0;
	}
