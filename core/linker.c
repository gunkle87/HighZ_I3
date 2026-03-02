#include "../includes/highz.h"
#include "primitives.h"
#include <stddef.h>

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
