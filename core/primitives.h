#ifndef PRIMITIVES_H
#define PRIMITIVES_H

#include "../includes/highz.h"

static inline uint8_t get_rails(Breadboard* bb, uint32_t net_id)
	{
	uint8_t s = bb->net_melt[net_id].physical;
	uint8_t unknown = !(s & 0x03);
	uint8_t l = (s & 0x01) | unknown;
	uint8_t h = ((s >> 1) & 0x01) | unknown;
	return (h << 1) | l;
	}

void eval_and(uint32_t gate_id, Breadboard* bb);

void eval_nand(uint32_t gate_id, Breadboard* bb);

void eval_or(uint32_t gate_id, Breadboard* bb);

void eval_nor(uint32_t gate_id, Breadboard* bb);

void eval_xor(uint32_t gate_id, Breadboard* bb);

void eval_xnor(uint32_t gate_id, Breadboard* bb);

void eval_not(uint32_t gate_id, Breadboard* bb);

void eval_tristate(uint32_t gate_id, Breadboard* bb);

void drive_pullup(uint32_t gate_id, Breadboard* bb);

void drive_pulldown(uint32_t gate_id, Breadboard* bb);

void eval_dff_p(uint32_t gate_id, Breadboard* bb);

void eval_dff_n(uint32_t gate_id, Breadboard* bb);

void eval_dlatch(uint32_t gate_id, Breadboard* bb);

void eval_dff_ar(uint32_t gate_id, Breadboard* bb);

void eval_sram(uint32_t gate_id, Breadboard* bb);

#endif
