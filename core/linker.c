#include "../includes/highz.h"
#include "primitives.h"
#include <stddef.h>

void bind_gate_function(Gate* g, uint8_t type)
	{
	switch(type)
		{
		case 0:  g->eval_func = &eval_and;      break;
		case 1:  g->eval_func = &eval_nand;     break;
		case 2:  g->eval_func = &eval_or;       break;
		case 3:  g->eval_func = &eval_nor;      break;
		case 4:  g->eval_func = &eval_xor;      break;
		case 5:  g->eval_func = &eval_xnor;     break;
		case 6:  g->eval_func = &eval_not;      break;
		case 7:  g->eval_func = &eval_buf;      break;
		case 8:  g->eval_func = &eval_tristate; break;
		case 9:  g->eval_func = &eval_vcc;      break;
		case 10: g->eval_func = &eval_gnd;      break;
		case 11: g->eval_func = &eval_pullup;   break;
		case 12: g->eval_func = &eval_pulldown; break;
		default: g->eval_func = NULL;           break;
		}

	}

int link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count)
	{
	Gate* g = &bb->gate_matrix[gate_id];
	if (bb->pin_top > bb->pin_capacity || count > (bb->pin_capacity - bb->pin_top))
		{
		return -1;
		}

	g->input_offset = bb->pin_top;
	g->input_count = count;
	for (uint32_t i = 0; i < count; i++)
		{
		bb->pin_array[bb->pin_top++] = inputs[i];
		}

	return 0;
	}
