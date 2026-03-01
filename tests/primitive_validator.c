#include <stdint.h>
#include <stdio.h>
#include "../includes/highz.h"

typedef struct GateSpec
	{
	const char* name;
	uint8_t type;
	} GateSpec;

static uint8_t to_rails(uint8_t state)
	{
	uint8_t unknown = (uint8_t)(!(state & 0x03u));
	uint8_t l = (uint8_t)((state & 0x01u) | unknown);
	uint8_t h = (uint8_t)(((state >> 1) & 0x01u) | unknown);
	return (uint8_t)((h << 1) | l);
	}

static uint8_t rails_to_strong_state(uint8_t rails)
	{
	switch (rails & 0x03u)
		{
		case 0x01u:
			return STATE_S_LOW;
		case 0x02u:
			return STATE_S_HIGH;
		default:
			return STATE_S_X;
		}

	}

static uint8_t expected_binary_state(uint8_t gate_type, uint8_t a_state, uint8_t b_state)
	{
	uint8_t a_rails = to_rails(a_state);
	uint8_t b_rails = to_rails(b_state);
	uint8_t al = (uint8_t)(a_rails & 1u);
	uint8_t ah = (uint8_t)((a_rails >> 1) & 1u);
	uint8_t bl = (uint8_t)(b_rails & 1u);
	uint8_t bh = (uint8_t)((b_rails >> 1) & 1u);
	uint8_t out_l = 1u;
	uint8_t out_h = 1u;
	uint8_t any_x = 0u;
	uint8_t raw_h = 0u;
	switch (gate_type)
		{
		case GATE_AND:
			out_l = (uint8_t)(al | bl);
			out_h = (uint8_t)(ah & bh);
			break;
		case GATE_OR:
			out_l = (uint8_t)(al & bl);
			out_h = (uint8_t)(ah | bh);
			break;
		case GATE_NAND:
			out_l = (uint8_t)(ah & bh);
			out_h = (uint8_t)(al | bl);
			break;
		case GATE_NOR:
			out_l = (uint8_t)(ah | bh);
			out_h = (uint8_t)(al & bl);
			break;
		case GATE_XOR:
			any_x = (uint8_t)((al & ah) | (bl & bh));
			raw_h = (uint8_t)(ah ^ bh);
			out_l = (uint8_t)(((raw_h ? 0u : 1u) | any_x) & 1u);
			out_h = (uint8_t)((raw_h | any_x) & 1u);
			break;
		case GATE_XNOR:
			any_x = (uint8_t)((al & ah) | (bl & bh));
			raw_h = (uint8_t)(ah ^ bh);
			out_l = (uint8_t)((raw_h | any_x) & 1u);
			out_h = (uint8_t)(((raw_h ? 0u : 1u) | any_x) & 1u);
			break;
		default:
			return STATE_S_X;
		}

	return rails_to_strong_state((uint8_t)(out_l | (out_h << 1)));
	}

static const char* state_name(uint8_t state)
	{
	switch (state)
		{
		case STATE_S_LOW:
			return "0";
		case STATE_S_HIGH:
			return "1";
		case STATE_S_X:
			return "X";
		case STATE_HI_Z:
			return "Z";
		case STATE_W_LOW:
			return "w0";
		case STATE_W_HIGH:
			return "w1";
		case STATE_W_X:
			return "wX";
		case STATE_UNINIT:
			return "U";
		default:
			return "?";
		}

	}

static int run_binary_case(const GateSpec* gate, uint8_t a_state, uint8_t b_state)
	{
	Breadboard bb;
	uint32_t inputs[2] = { 0u, 1u };
	uint8_t expected = expected_binary_state(gate->type, a_state, b_state);
	uint8_t actual = STATE_UNINIT;
	if (init_breadboard(&bb, 3u, 1u, 2u, 0u) != 0)
		{
		printf("FAIL init for %s (%s,%s)\n", gate->name, state_name(a_state), state_name(b_state));
		return 1;
		}

	bb.gate_matrix[0].output_net = 2u;
	bind_gate_function(&bb.gate_matrix[0], gate->type);
	if (link_pins(&bb, 0u, inputs, 2u) != 0)
		{
		printf("FAIL link for %s (%s,%s)\n", gate->name, state_name(a_state), state_name(b_state));
		destroy_breadboard(&bb);
		return 1;
		}

	bb.net_matrix_physical[0] = a_state;
	bb.net_matrix_physical[1] = b_state;
	bb.net_matrix_physical[2] = STATE_UNINIT;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	actual = bb.net_matrix_physical[2];
	destroy_breadboard(&bb);
	if (actual != expected)
		{
		printf("FAIL %s(%s,%s) expected=%u(%s) actual=%u(%s)\n",
			gate->name,
			state_name(a_state),
			state_name(b_state),
			expected,
			state_name(expected),
			actual,
			state_name(actual));
		return 1;
		}

	return 0;
	}

static int run_tristate_en_low_case(uint8_t data_state)
	{
	Breadboard bb;
	uint32_t inputs[2] = { 0u, 1u };
	uint8_t expected = STATE_HI_Z;
	uint8_t actual = STATE_UNINIT;
	if (init_breadboard(&bb, 3u, 1u, 2u, 0u) != 0)
		{
		printf("FAIL init for TRISTATE EN=0 DATA=%s\n", state_name(data_state));
		return 1;
		}

	bb.gate_matrix[0].output_net = 2u;
	bind_gate_function(&bb.gate_matrix[0], GATE_TRISTATE);
	if (link_pins(&bb, 0u, inputs, 2u) != 0)
		{
		printf("FAIL link for TRISTATE EN=0 DATA=%s\n", state_name(data_state));
		destroy_breadboard(&bb);
		return 1;
		}

	bb.net_matrix_physical[0] = data_state;
	bb.net_matrix_physical[1] = STATE_S_LOW;
	bb.net_matrix_physical[2] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	actual = bb.net_matrix_physical[2];
	destroy_breadboard(&bb);
	if (actual != expected)
		{
		printf("FAIL TRISTATE(DATA=%s,EN=0) expected=%u(%s) actual=%u(%s)\n",
			state_name(data_state),
			expected,
			state_name(expected),
			actual,
			state_name(actual));
		return 1;
		}

	return 0;
	}

static int run_pull_case(uint8_t gate_type, const char* gate_name, uint8_t expected)
	{
	Breadboard bb;
	uint8_t actual = STATE_UNINIT;
	if (init_breadboard(&bb, 1u, 1u, 0u, 0u) != 0)
		{
		printf("FAIL init for %s\n", gate_name);
		return 1;
		}

	bb.gate_matrix[0].output_net = 0u;
	bind_gate_function(&bb.gate_matrix[0], (GateType)gate_type);
	bb.net_matrix_physical[0] = STATE_HI_Z;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	actual = bb.net_matrix_physical[0];
	destroy_breadboard(&bb);
	if (actual != expected)
		{
		printf("FAIL %s expected=%u(%s) actual=%u(%s)\n",
			gate_name,
			expected,
			state_name(expected),
			actual,
			state_name(actual));
		return 1;
		}

	return 0;
	}

static int run_dff_p_case()
	{
	Breadboard bb;
	uint32_t inputs[2] = { 0u, 1u };
	if (init_breadboard(&bb, 3u, 1u, 2u, 0u) != 0) return 1;
	bb.gate_matrix[0].output_net = 2u;
	bind_gate_function(&bb.gate_matrix[0], GATE_DFF_P);
	link_pins(&bb, 0u, inputs, 2u);
	bb.net_matrix_physical[0] = STATE_S_LOW;
	bb.net_matrix_physical[1] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	bb.net_matrix_physical[0] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	uint8_t res = (bb.net_matrix_physical[2] == STATE_S_HIGH) ? 0 : 1;
	destroy_breadboard(&bb);
	return res;
	}

static int run_dff_stable_case()
	{
	Breadboard bb;
	uint32_t inputs[2] = { 0u, 1u };
	if (init_breadboard(&bb, 3u, 1u, 2u, 0u) != 0) return 1;
	bb.gate_matrix[0].output_net = 2u;
	bind_gate_function(&bb.gate_matrix[0], GATE_DFF_P);
	link_pins(&bb, 0u, inputs, 2u);
	bb.net_matrix_physical[0] = STATE_S_HIGH;
	bb.net_matrix_physical[1] = STATE_S_LOW;
	bb.gate_matrix[0].last_state = STATE_S_HIGH;
	bb.net_matrix_physical[2] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	uint8_t res = (bb.net_matrix_physical[2] == STATE_S_HIGH) ? 0 : 1;
	destroy_breadboard(&bb);
	return res;
	}

static int run_dff_ar_case()
	{
	Breadboard bb;
	uint32_t inputs[3] = { 0u, 1u, 2u };
	if (init_breadboard(&bb, 4u, 1u, 3u, 0u) != 0) return 1;
	bb.gate_matrix[0].output_net = 3u;
	bind_gate_function(&bb.gate_matrix[0], GATE_DFF_AR);
	link_pins(&bb, 0u, inputs, 3u);
	bb.net_matrix_physical[0] = STATE_S_LOW;
	bb.net_matrix_physical[1] = STATE_S_HIGH;
	bb.net_matrix_physical[2] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	uint8_t res = (bb.net_matrix_physical[3] == STATE_S_LOW) ? 0 : 1;
	destroy_breadboard(&bb);
	return res;
	}

static int run_dlatch_case()
	{
	Breadboard bb;
	uint32_t inputs[2] = { 0u, 1u };
	if (init_breadboard(&bb, 3u, 1u, 2u, 0u) != 0) return 1;
	bb.gate_matrix[0].output_net = 2u;
	bind_gate_function(&bb.gate_matrix[0], GATE_DLATCH);
	link_pins(&bb, 0u, inputs, 2u);
	bb.net_matrix_physical[0] = STATE_S_HIGH;
	bb.net_matrix_physical[1] = STATE_S_LOW;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	uint8_t res = (bb.net_matrix_physical[2] == STATE_S_LOW) ? 0 : 1;
	destroy_breadboard(&bb);
	return res;
	}

static int run_sram_case()
	{
	Breadboard bb;
	uint32_t inputs[2] = { 0u, 1u };
	if (init_breadboard(&bb, 3u, 1u, 2u, 0u) != 0) return 1;
	bb.gate_matrix[0].output_net = 2u;
	bind_gate_function(&bb.gate_matrix[0], GATE_SRAM);
	link_pins(&bb, 0u, inputs, 2u);
	bb.net_matrix_physical[0] = STATE_S_HIGH;
	bb.net_matrix_physical[1] = STATE_S_HIGH;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	bb.net_matrix_physical[0] = STATE_S_LOW;
	bb.current_stack[bb.current_top++] = 0u;
	step_delta(&bb);
	uint8_t res = (bb.net_matrix_physical[2] == STATE_S_HIGH) ? 0 : 1;
	destroy_breadboard(&bb);
	return res;
	}

int main(void)
	{
	GateSpec gates[] =
		{
		{ "AND", GATE_AND },
		{ "OR", GATE_OR },
		{ "XOR", GATE_XOR },
		{ "NAND", GATE_NAND },
		{ "NOR", GATE_NOR },
		{ "XNOR", GATE_XNOR }
		};

	uint8_t states[] = { STATE_S_LOW, STATE_S_HIGH, STATE_S_X, STATE_HI_Z };
	uint32_t pass_count = 0u;
	uint32_t fail_count = 0u;
	for (uint32_t g = 0u; g < (uint32_t)(sizeof(gates) / sizeof(gates[0])); g++)
		{
		for (uint32_t a = 0u; a < (uint32_t)(sizeof(states) / sizeof(states[0])); a++)
			{
			for (uint32_t b = 0u; b < (uint32_t)(sizeof(states) / sizeof(states[0])); b++)
				{
				if (run_binary_case(&gates[g], states[a], states[b]) == 0)
					{
					pass_count++;
					}
				else
					{
					fail_count++;
					}

				}

			}

		}

	for (uint32_t i = 0u; i < (uint32_t)(sizeof(states) / sizeof(states[0])); i++)
		{
		if (run_tristate_en_low_case(states[i]) == 0)
			{
			pass_count++;
			}
		else
			{
			fail_count++;
			}

		}

	if (run_pull_case(GATE_PULLUP, "PULLUP", STATE_W_HIGH) == 0)
		{
		pass_count++;
		}
	else
		{
		fail_count++;
		}

	if (run_pull_case(GATE_PULLDOWN, "PULLDOWN", STATE_W_LOW) == 0)
		{
		pass_count++;
		}
	else
		{
		fail_count++;
		}

	if (run_dff_p_case() == 0) pass_count++; else fail_count++;
	if (run_dff_stable_case() == 0) pass_count++; else fail_count++;
	if (run_dff_ar_case() == 0) pass_count++; else fail_count++;
	if (run_dlatch_case() == 0) pass_count++; else fail_count++;
	if (run_sram_case() == 0) pass_count++; else fail_count++;

	printf("primitive_validator: pass=%u fail=%u total=%u\n", pass_count, fail_count, pass_count + fail_count);
	return (fail_count == 0u) ? 0 : 1;
	}
