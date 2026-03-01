#define _POSIX_C_SOURCE 199309L
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include "../includes/highz.h"

int main(void)
	{
	Breadboard bb;
	const uint32_t net_count = 11;
	const uint32_t gate_count = 10;
	const uint32_t pin_count = 19;
	
	if (init_breadboard(&bb, net_count, gate_count, pin_count, 100) != 0)
		{
		return 1;
		}

	// Gate 0-3: DFFs
	uint32_t dff0_in[2] = { 0, 1 }; // CLK, D0
	uint32_t dff1_in[2] = { 0, 3 }; // CLK, D1
	uint32_t dff2_in[2] = { 0, 5 }; // CLK, D2
	uint32_t dff3_in[2] = { 0, 7 }; // CLK, D3
	
	bb.gate_matrix[0].output_net = 2; // Q0
	bb.gate_matrix[1].output_net = 4; // Q1
	bb.gate_matrix[2].output_net = 6; // Q2
	bb.gate_matrix[3].output_net = 8; // Q3
	
	bind_gate_function(&bb.gate_matrix[0], GATE_DFF_P);
	bind_gate_function(&bb.gate_matrix[1], GATE_DFF_P);
	bind_gate_function(&bb.gate_matrix[2], GATE_DFF_P);
	bind_gate_function(&bb.gate_matrix[3], GATE_DFF_P);
	
	link_pins(&bb, 0, dff0_in, 2);
	link_pins(&bb, 1, dff1_in, 2);
	link_pins(&bb, 2, dff2_in, 2);
	link_pins(&bb, 3, dff3_in, 2);

	// Gate 4: NOT (Q0 -> D0)
	uint32_t not_in[1] = { 2 };
	bb.gate_matrix[4].output_net = 1;
	bind_gate_function(&bb.gate_matrix[4], GATE_NOT);
	link_pins(&bb, 4, not_in, 1);

	// Gate 5: XOR (Q1, Q0 -> D1)
	uint32_t xor1_in[2] = { 4, 2 };
	bb.gate_matrix[5].output_net = 3;
	bind_gate_function(&bb.gate_matrix[5], GATE_XOR);
	link_pins(&bb, 5, xor1_in, 2);

	// Gate 6: AND (Q1, Q0 -> C1)
	uint32_t and1_in[2] = { 4, 2 };
	bb.gate_matrix[6].output_net = 9;
	bind_gate_function(&bb.gate_matrix[6], GATE_AND);
	link_pins(&bb, 6, and1_in, 2);

	// Gate 7: XOR (Q2, C1 -> D2)
	uint32_t xor2_in[2] = { 6, 9 };
	bb.gate_matrix[7].output_net = 5;
	bind_gate_function(&bb.gate_matrix[7], GATE_XOR);
	link_pins(&bb, 7, xor2_in, 2);

	// Gate 8: AND (Q2, C1 -> C2)
	uint32_t and2_in[2] = { 6, 9 };
	bb.gate_matrix[8].output_net = 10;
	bind_gate_function(&bb.gate_matrix[8], GATE_AND);
	link_pins(&bb, 8, and2_in, 2);

	// Gate 9: XOR (Q3, C2 -> D3)
	uint32_t xor3_in[2] = { 8, 10 };
	bb.gate_matrix[9].output_net = 7;
	bind_gate_function(&bb.gate_matrix[9], GATE_XOR);
	link_pins(&bb, 9, xor3_in, 2);

	// Adjacency Setup (Minimal for bench)
	// We'll just manually trigger all gates each cycle for worst-case bench
	
	const uint32_t iterations = 1000000;
	clock_t start = clock();
	
	for (uint32_t i = 0; i < iterations; i++)
		{
		// Toggle Clock
		bb.net_matrix_physical[0] = (i % 2) ? STATE_S_HIGH : STATE_S_LOW;
		
		// Force all gates to evaluate
		bb.current_top = 0;
		for (uint32_t g = 0; g < gate_count; g++)
			{
			bb.current_stack[bb.current_top++] = g;
			}

		step_delta(&bb);
		}

	clock_t end = clock();
	
	double elapsed_ns = (double)(end - start) / CLOCKS_PER_SEC * 1.0e9;
	printf("Mean Delta Time: %.2f ns\n", elapsed_ns / iterations);
	
	destroy_breadboard(&bb);
	return 0;
	}
