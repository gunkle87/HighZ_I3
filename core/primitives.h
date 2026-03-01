#ifndef PRIMITIVES_H
#define PRIMITIVES_H

#include "../includes/highz.h"

static inline uint8_t get_rails(Breadboard* bb, uint32_t net_id)
	{
	uint8_t s = bb->net_matrix_physical[net_id];
	uint8_t unknown = !(s & 0x03);
	uint8_t l = (s & 0x01) | unknown;
	uint8_t h = ((s >> 1) & 0x01) | unknown;
	return (h << 1) | l;
	}

void eval_and(Gate* g, Breadboard* bb);

void eval_nand(Gate* g, Breadboard* bb);

void eval_or(Gate* g, Breadboard* bb);

void eval_nor(Gate* g, Breadboard* bb);

void eval_xor(Gate* g, Breadboard* bb);

void eval_xnor(Gate* g, Breadboard* bb);

void eval_not(Gate* g, Breadboard* bb);

void eval_tristate(Gate* g, Breadboard* bb);

void drive_pullup(Gate* g, Breadboard* bb);

void drive_pulldown(Gate* g, Breadboard* bb);

void eval_dff_p(Gate* g, Breadboard* bb);

void eval_dff_n(Gate* g, Breadboard* bb);

void eval_dlatch(Gate* g, Breadboard* bb);

void eval_dff_ar(Gate* g, Breadboard* bb);

void eval_sram(Gate* g, Breadboard* bb);

#endif
