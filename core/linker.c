#include "../includes/highz.h"
#include "primitives.h"
#include <stddef.h>

void bind_gate_function(Gate* g, uint8_t type)
	{
	g->type = type;
	switch(type)
		{
		case GATE_AND:      g->eval_func = &eval_and;      break;
		case GATE_OR:       g->eval_func = &eval_or;       break;
		case GATE_NAND:     g->eval_func = &eval_nand;     break;
		case GATE_NOR:      g->eval_func = &eval_nor;      break;
		case GATE_XOR:      g->eval_func = &eval_xor;      break;
		case GATE_XNOR:     g->eval_func = &eval_xnor;     break;
		case GATE_NOT:      g->eval_func = &eval_not;      break;
		case GATE_TRISTATE: g->eval_func = &eval_tristate; break;
		case GATE_PULLUP:   g->eval_func = &drive_pullup;   break;
		case GATE_PULLDOWN: g->eval_func = &drive_pulldown; break;
		case GATE_DFF_P:    g->eval_func = &eval_dff_p;    break;
		case GATE_DFF_N:    g->eval_func = &eval_dff_n;    break;
		case GATE_DLATCH:   g->eval_func = &eval_dlatch;   break;
		case GATE_DFF_AR:   g->eval_func = &eval_dff_ar;   break;
		case GATE_SRAM:     g->eval_func = &eval_sram;     break;
		default:            g->eval_func = NULL;           break;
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
