#include "../includes/highz.h"
#include "primitives.h"

static inline void mark_net_dirty(Breadboard* bb, uint32_t net)
	{
	if (net >= bb->net_count)
		{
		return;
		}

	if (bb->net_dirty[net] == 0)
		{
		bb->net_dirty[net] = 1;
		if (bb->dirty_top < bb->net_count)
			{
			bb->dirty_nets[bb->dirty_top++] = net;
			}

		}

	}

static inline void drive_lh(Breadboard* bb, uint32_t net, uint8_t lh)
	{
	uint8_t l = lh & 1;
	uint8_t h = (lh >> 1) & 1;
	uint8_t drive = (uint8_t)((l << 2) | (h << 3));
	uint32_t idx = net >> 1;
	if (net & 1)
		{
		bb->net_matrix[idx] |= (drive << 4);
		}
	else
		{
		bb->net_matrix[idx] |= (drive & 0x0F);
		}

	mark_net_dirty(bb, net);
	}

void eval_and(Gate* g, Breadboard* bb)
	{
	uint8_t res_l = 0;
	uint8_t res_h = 1;
	for (uint32_t i = 0; i < g->input_count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset + i]);
		res_l |= (rails & 1);
		res_h &= ((rails >> 1) & 1);
		}

	drive_lh(bb, g->output_net, (uint8_t)(res_l | (res_h << 1)));
	}

void eval_nand(Gate* g, Breadboard* bb)
	{
	uint8_t res_l = 0;
	uint8_t res_h = 1;
	for (uint32_t i = 0; i < g->input_count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset + i]);
		res_l |= (rails & 1);
		res_h &= ((rails >> 1) & 1);
		}

	drive_lh(bb, g->output_net, (uint8_t)(res_h | (res_l << 1)));
	}

void eval_or(Gate* g, Breadboard* bb)
	{
	uint8_t res_l = 1;
	uint8_t res_h = 0;
	for (uint32_t i = 0; i < g->input_count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset + i]);
		res_l &= (rails & 1);
		res_h |= ((rails >> 1) & 1);
		}

	drive_lh(bb, g->output_net, (uint8_t)(res_l | (res_h << 1)));
	}

void eval_nor(Gate* g, Breadboard* bb)
	{
	uint8_t res_l = 1;
	uint8_t res_h = 0;
	for (uint32_t i = 0; i < g->input_count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset + i]);
		res_l &= (rails & 1);
		res_h |= ((rails >> 1) & 1);
		}

	drive_lh(bb, g->output_net, (uint8_t)(res_h | (res_l << 1)));
	}

void eval_xor(Gate* g, Breadboard* bb)
	{
	uint8_t any_x = 0;
	uint8_t res_h = 0;
	for (uint32_t i = 0; i < g->input_count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset + i]);
		any_x |= (uint8_t)((rails & 1) & ((rails >> 1) & 1));
		res_h ^= (uint8_t)((rails >> 1) & 1);
		}

		{
		uint8_t res_l = (uint8_t)(((res_h ? 0u : 1u) | any_x) & 1u);
		uint8_t out_h = (uint8_t)((res_h | any_x) & 1u);
		drive_lh(bb, g->output_net, (uint8_t)(res_l | (out_h << 1)));
		}

	}

void eval_xnor(Gate* g, Breadboard* bb)
	{
	uint8_t any_x = 0;
	uint8_t res_h = 0;
	for (uint32_t i = 0; i < g->input_count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset + i]);
		any_x |= (uint8_t)((rails & 1) & ((rails >> 1) & 1));
		res_h ^= (uint8_t)((rails >> 1) & 1);
		}

		{
		uint8_t raw_l = (uint8_t)(res_h ? 0u : 1u);
		uint8_t raw_h = (uint8_t)(res_h & 1u);
		uint8_t out_l = (uint8_t)((raw_h | any_x) & 1u);
		uint8_t out_h = (uint8_t)((raw_l | any_x) & 1u);
		drive_lh(bb, g->output_net, (uint8_t)(out_l | (out_h << 1)));
		}

	}

void eval_not(Gate* g, Breadboard* bb)
	{
	uint8_t rails = get_rails(bb, bb->pin_array[g->input_offset]);
	drive_lh(bb, g->output_net, (uint8_t)(((rails >> 1) & 1) | ((rails & 1) << 1)));
	}

void eval_tristate(Gate* g, Breadboard* bb)
	{
	uint8_t data_rails = get_rails(bb, bb->pin_array[g->input_offset]);
	uint8_t en_rails = get_rails(bb, bb->pin_array[g->input_offset + 1]);
	uint8_t en_true = (uint8_t)(((en_rails & 1u) == 0u) && (((en_rails >> 1) & 1u) != 0u));
	uint8_t en_false = (uint8_t)(((en_rails & 1u) != 0u) && (((en_rails >> 1) & 1u) == 0u));
	mark_net_dirty(bb, g->output_net);
	if (en_true)
		{
		drive_lh(bb, g->output_net, data_rails);
		}
	else if (!en_false)
		{
		drive_lh(bb, g->output_net, 0x03);
		}

	}

void drive_pullup(Gate* g, Breadboard* bb)
	{
	uint32_t net = g->output_net;
	uint32_t idx = net >> 1;
	if (net & 1)
		{
		bb->net_matrix[idx] |= (LANE_WH << 4);
		}
	else
		{
		bb->net_matrix[idx] |= (LANE_WH & MAILBAG_MASK);
		}

	mark_net_dirty(bb, net);
	}

void drive_pulldown(Gate* g, Breadboard* bb)
	{
	uint32_t net = g->output_net;
	uint32_t idx = net >> 1;
	if (net & 1)
		{
		bb->net_matrix[idx] |= (LANE_WL << 4);
		}
	else
		{
		bb->net_matrix[idx] |= (LANE_WL & MAILBAG_MASK);
		}

	mark_net_dirty(bb, net);
	}

void eval_dff_p(Gate* g, Breadboard* bb)
	{
	uint32_t clk_net = bb->pin_array[g->input_offset];
	uint32_t d_net = bb->pin_array[g->input_offset + 1];
	uint8_t clk_phys = bb->net_matrix_physical[clk_net];
	if (is_high(clk_phys) && is_low(g->last_state))
		{
		drive_lh(bb, g->output_net, get_rails(bb, d_net));
		}

	}

void eval_dff_n(Gate* g, Breadboard* bb)
	{
	uint32_t clk_net = bb->pin_array[g->input_offset];
	uint32_t d_net = bb->pin_array[g->input_offset + 1];
	uint8_t clk_phys = bb->net_matrix_physical[clk_net];
	if (is_low(clk_phys) && is_high(g->last_state))
		{
		drive_lh(bb, g->output_net, get_rails(bb, d_net));
		}

	}

void eval_dlatch(Gate* g, Breadboard* bb)
	{
	uint32_t en_net = bb->pin_array[g->input_offset];
	uint32_t d_net = bb->pin_array[g->input_offset + 1];
	if (is_high(bb->net_matrix_physical[en_net]))
		{
		drive_lh(bb, g->output_net, get_rails(bb, d_net));
		}

	}

void eval_dff_ar(Gate* g, Breadboard* bb)
	{
	uint32_t clk_net = bb->pin_array[g->input_offset];
	uint32_t d_net = bb->pin_array[g->input_offset + 1];
	uint32_t rst_net = bb->pin_array[g->input_offset + 2];
	if (is_high(bb->net_matrix_physical[rst_net]))
		{
		drive_lh(bb, g->output_net, 0x01);
		}
	else if (is_high(bb->net_matrix_physical[clk_net]) && is_low(g->last_state))
		{
		drive_lh(bb, g->output_net, get_rails(bb, d_net));
		}

	}

void eval_sram(Gate* g, Breadboard* bb)
	{
	uint8_t s = g->last_state;
	uint8_t unknown = (uint8_t)(!(s & 0x03u));
	uint8_t l = (uint8_t)((s & 0x01u) | unknown);
	uint8_t h = (uint8_t)(((s >> 1) & 0x01u) | unknown);
	drive_lh(bb, g->output_net, (uint8_t)(l | (h << 1)));
	}
