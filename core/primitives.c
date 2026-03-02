#include "../includes/highz.h"
#include "primitives.h"

static inline void mark_net_dirty(Breadboard* bb, uint32_t net)
	{
	if (net >= bb->net_count)
		{
		return;
		}

	if (bb->net_melt[net].dirty == 0)
		{
		bb->net_melt[net].dirty = 1;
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
	bb->net_melt[net].mailbag |= drive;
	mark_net_dirty(bb, net);
	}

void eval_and(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t res_l = 0;
	uint8_t res_h = 1;
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t count = bb->gate_input_counts[gate_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[offset + i]);
		res_l |= (rails & 1);
		res_h &= ((rails >> 1) & 1);
		}

	drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(res_l | (res_h << 1)));
	}

void eval_nand(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t res_l = 0;
	uint8_t res_h = 1;
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t count = bb->gate_input_counts[gate_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[offset + i]);
		res_l |= (rails & 1);
		res_h &= ((rails >> 1) & 1);
		}

	drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(res_h | (res_l << 1)));
	}

void eval_or(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t res_l = 1;
	uint8_t res_h = 0;
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t count = bb->gate_input_counts[gate_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[offset + i]);
		res_l &= (rails & 1);
		res_h |= ((rails >> 1) & 1);
		}

	drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(res_l | (res_h << 1)));
	}

void eval_nor(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t res_l = 1;
	uint8_t res_h = 0;
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t count = bb->gate_input_counts[gate_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[offset + i]);
		res_l &= (rails & 1);
		res_h |= ((rails >> 1) & 1);
		}

	drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(res_h | (res_l << 1)));
	}

void eval_xor(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t any_x = 0;
	uint8_t res_h = 0;
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t count = bb->gate_input_counts[gate_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[offset + i]);
		any_x |= (uint8_t)((rails & 1) & ((rails >> 1) & 1));
		res_h ^= (uint8_t)((rails >> 1) & 1);
		}

		{
		uint8_t res_l = (uint8_t)(((res_h ? 0u : 1u) | any_x) & 1u);
		uint8_t out_h = (uint8_t)((res_h | any_x) & 1u);
		drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(res_l | (out_h << 1)));
		}

	}

void eval_xnor(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t any_x = 0;
	uint8_t res_h = 0;
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t count = bb->gate_input_counts[gate_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint8_t rails = get_rails(bb, bb->pin_array[offset + i]);
		any_x |= (uint8_t)((rails & 1) & ((rails >> 1) & 1));
		res_h ^= (uint8_t)((rails >> 1) & 1);
		}

		{
		uint8_t raw_l = (uint8_t)(res_h ? 0u : 1u);
		uint8_t raw_h = (uint8_t)(res_h & 1u);
		uint8_t out_l = (uint8_t)((raw_h | any_x) & 1u);
		uint8_t out_h = (uint8_t)((raw_l | any_x) & 1u);
		drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(out_l | (out_h << 1)));
		}

	}

void eval_not(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t rails = get_rails(bb, bb->pin_array[bb->gate_input_offsets[gate_id]]);
	drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(((rails >> 1) & 1) | ((rails & 1) << 1)));
	}

void eval_tristate(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint8_t data_rails = get_rails(bb, bb->pin_array[offset]);
	uint8_t en_rails = get_rails(bb, bb->pin_array[offset + 1]);
	uint8_t en_true = (uint8_t)(((en_rails & 1u) == 0u) && (((en_rails >> 1) & 1u) != 0u));
	uint8_t en_false = (uint8_t)(((en_rails & 1u) != 0u) && (((en_rails >> 1) & 1u) == 0u));
	uint32_t output_net = bb->gate_output_nets[gate_id];
	mark_net_dirty(bb, output_net);
	if (en_true)
		{
		drive_lh(bb, output_net, data_rails);
		}
	else if (!en_false)
		{
		drive_lh(bb, output_net, 0x03);
		}

	}

void drive_pullup(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t net = bb->gate_output_nets[gate_id];
	bb->net_melt[net].mailbag |= LANE_WH;
	mark_net_dirty(bb, net);
	}

void drive_pulldown(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t net = bb->gate_output_nets[gate_id];
	bb->net_melt[net].mailbag |= LANE_WL;
	mark_net_dirty(bb, net);
	}

void eval_dff_p(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t clk_net = bb->pin_array[offset];
	uint32_t d_net = bb->pin_array[offset + 1];
	uint8_t clk_phys = bb->net_melt[clk_net].physical;
	if (is_high(clk_phys) && is_low(bb->gate_last_states[gate_id]))
		{
		drive_lh(bb, bb->gate_output_nets[gate_id], get_rails(bb, d_net));
		}

	}

void eval_dff_n(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t clk_net = bb->pin_array[offset];
	uint32_t d_net = bb->pin_array[offset + 1];
	uint8_t clk_phys = bb->net_melt[clk_net].physical;
	if (is_low(clk_phys) && is_high(bb->gate_last_states[gate_id]))
		{
		drive_lh(bb, bb->gate_output_nets[gate_id], get_rails(bb, d_net));
		}

	}

void eval_dlatch(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t en_net = bb->pin_array[offset];
	uint32_t d_net = bb->pin_array[offset + 1];
	if (is_high(bb->net_melt[en_net].physical))
		{
		drive_lh(bb, bb->gate_output_nets[gate_id], get_rails(bb, d_net));
		}

	}

void eval_dff_ar(uint32_t gate_id, Breadboard* bb)
	{
	uint32_t offset = bb->gate_input_offsets[gate_id];
	uint32_t clk_net = bb->pin_array[offset];
	uint32_t d_net = bb->pin_array[offset + 1];
	uint32_t rst_net = bb->pin_array[offset + 2];
	if (is_high(bb->net_melt[rst_net].physical))
		{
		drive_lh(bb, bb->gate_output_nets[gate_id], 0x01);
		}
	else if (is_high(bb->net_melt[clk_net].physical) && is_low(bb->gate_last_states[gate_id]))
		{
		drive_lh(bb, bb->gate_output_nets[gate_id], get_rails(bb, d_net));
		}

	}

void eval_sram(uint32_t gate_id, Breadboard* bb)
	{
	uint8_t s = bb->gate_last_states[gate_id];
	uint8_t unknown = (uint8_t)(!(s & 0x03u));
	uint8_t l = (uint8_t)((s & 0x01u) | unknown);
	uint8_t h = (uint8_t)(((s >> 1) & 0x01u) | unknown);
	drive_lh(bb, bb->gate_output_nets[gate_id], (uint8_t)(l | (h << 1)));
	}
