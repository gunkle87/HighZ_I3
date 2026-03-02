#include "iscas_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_LINE 1024
#define MAX_NETS 20000

typedef struct NetEntry
	{
	char* name;
	uint32_t id;
	} NetEntry;

typedef struct ParserState
	{
	NetEntry* entries;
	uint32_t entry_count;
	uint32_t entry_capacity;
	} ParserState;

static uint32_t get_or_create_net(ParserState* state, const char* name)
	{
	for (uint32_t i = 0; i < state->entry_count; i++)
		{
		if (strcmp(state->entries[i].name, name) == 0)
			{
			return state->entries[i].id;
			}

		}

	if (state->entry_count >= state->entry_capacity)
		{
		return 0;
		}

	state->entries[state->entry_count].name = strdup(name);
	state->entries[state->entry_count].id = state->entry_count;
	return state->entries[state->entry_count++].id;
	}

static char* trim(char* str)
	{
	while(isspace((unsigned char)*str)) str++;
	if(*str == 0) return str;
	char* end = str + strlen(str) - 1;
	while(end > str && isspace((unsigned char)*end)) end--;
	end[1] = '\0';
	return str;
	}

int parse_bench_file(const char* filename, BenchNetlist* netlist)
	{
	FILE* fp = fopen(filename, "r");
	if (!fp) return -1;

	memset(netlist, 0, sizeof(BenchNetlist));
	ParserState state;
	state.entry_capacity = MAX_NETS;
	state.entries = calloc(MAX_NETS, sizeof(NetEntry));
	state.entry_count = 0;

	char line[MAX_LINE];
	uint32_t gate_count = 0;
	uint32_t pin_count = 0;

	while (fgets(line, sizeof(line), fp))
		{
		char* t = trim(line);
		if (t[0] == '#' || t[0] == '\0') continue;

		if (strncmp(t, "INPUT", 5) == 0)
			{
			char* name = strchr(t, '(');
			if (name)
				{
				name++;
				char* end = strchr(name, ')');
				if (end) *end = '\0';
				get_or_create_net(&state, trim(name));
				netlist->pi_count++;
				}

			}
		else if (strncmp(t, "OUTPUT", 6) == 0)
			{
			netlist->po_count++;
			}
		else if (strchr(t, '='))
			{
			gate_count++;
			char* eq = strchr(t, '=');
			*eq = '\0';
			get_or_create_net(&state, trim(t)); // Gate Output Net
			
			char* args = strchr(eq + 1, '(');
			if (args)
				{
				args++;
				char* close_p = strchr(args, ')');
				if (close_p) *close_p = '\0';

				if (strstr(eq + 1, "DFF"))
					{
					get_or_create_net(&state, trim(args));
					pin_count += 2; // CLK + D
					}
				else
					{
					char* arg_copy = strdup(args);
					char* token = strtok(arg_copy, ",");
					while (token)
						{
						get_or_create_net(&state, trim(token));
						pin_count++;
						token = strtok(NULL, ",");
						}

					free(arg_copy);
					}

				}

			}

		}

	rewind(fp);
	while (fgets(line, sizeof(line), fp))
		{
		if (strstr(line, "DFF"))
			{
			netlist->has_sequential = 1;
			break;
			}

		}

	if (netlist->has_sequential)
		{
		netlist->global_clk_net = get_or_create_net(&state, "GLOBAL_CLOCK");
		pin_count += gate_count;
		}

	uint32_t* fanout_counts = calloc(state.entry_count, sizeof(uint32_t));
	rewind(fp);
	while (fgets(line, sizeof(line), fp))
		{
		char* t = trim(line);
		if (t[0] == '#' || t[0] == '\0' || !strchr(t, '=')) continue;

		char* args = strchr(t, '(');
		if (args)
			{
			args++;
			char* close_p = strchr(args, ')');
			if (close_p) *close_p = '\0';
			
			if (strstr(t, "DFF"))
				{
				fanout_counts[netlist->global_clk_net]++;
				fanout_counts[get_or_create_net(&state, trim(args))]++;
				}
			else
				{
				char* token = strtok(args, ",");
				while (token)
					{
					fanout_counts[get_or_create_net(&state, trim(token))]++;
					token = strtok(NULL, ",");
					}

				}

			}

		}

	uint32_t total_adj = 0;
	for (uint32_t i = 0; i < state.entry_count; i++)
		{
		total_adj += fanout_counts[i];
		}

	if (init_breadboard(&netlist->bb, state.entry_count, gate_count, pin_count, total_adj) != 0)
		{
		free(fanout_counts);
		fclose(fp);
		return -1;
		}

	uint32_t current_offset = 0;
	for (uint32_t i = 0; i < state.entry_count; i++)
		{
		netlist->bb.net_adj_offsets[i] = current_offset;
		current_offset += fanout_counts[i];
		netlist->bb.net_adj_counts[i] = 0;
		}

	free(fanout_counts);
	netlist->pi_nets = malloc(netlist->pi_count * sizeof(uint32_t));
	netlist->po_nets = malloc(netlist->po_count * sizeof(uint32_t));
	
	uint32_t pi_idx = 0;
	uint32_t po_idx = 0;
	uint32_t current_gate = 0;

	rewind(fp);
	while (fgets(line, sizeof(line), fp))
		{
		char* t = trim(line);
		if (t[0] == '#' || t[0] == '\0') continue;

		if (strncmp(t, "INPUT", 5) == 0)
			{
			char* name = strchr(t, '(');
			if (name)
				{
				name++;
				char* end = strchr(name, ')');
				if (end) *end = '\0';
				netlist->pi_nets[pi_idx++] = get_or_create_net(&state, trim(name));
				}

			}
		else if (strncmp(t, "OUTPUT", 6) == 0)
			{
			char* name = strchr(t, '(');
			if (name)
				{
				name++;
				char* end = strchr(name, ')');
				if (end) *end = '\0';
				netlist->po_nets[po_idx++] = get_or_create_net(&state, trim(name));
				}

			}
		else if (strchr(t, '='))
			{
			char* eq = strchr(t, '=');
			*eq = '\0';
			char* out_name = trim(t);
			char* func_part = trim(eq + 1);
			char* open_p = strchr(func_part, '(');
			if (!open_p) continue;
			*open_p = '\0';
			char* func_name = trim(func_part);
			char* args = open_p + 1;
			char* close_p = strchr(args, ')');
			if (close_p) *close_p = '\0';

			uint32_t out_id = get_or_create_net(&state, out_name);
			uint32_t in_ids[1024];
			uint32_t in_count = 0;

			if (strcmp(func_name, "DFF") == 0)
				{
				in_ids[0] = netlist->global_clk_net;
				in_ids[1] = get_or_create_net(&state, trim(args));
				in_count = 2;
				}
			else
				{
				char* token = strtok(args, ",");
				while (token && in_count < 1024)
					{
					in_ids[in_count++] = get_or_create_net(&state, trim(token));
					token = strtok(NULL, ",");
					}

				}

			netlist->bb.gate_output_nets[current_gate] = out_id;

			if (strcmp(func_name, "AND") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_AND);
			else if (strcmp(func_name, "NAND") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_NAND);
			else if (strcmp(func_name, "OR") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_OR);
			else if (strcmp(func_name, "NOR") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_NOR);
			else if (strcmp(func_name, "XOR") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_XOR);
			else if (strcmp(func_name, "NOT") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_NOT);
			else if (strcmp(func_name, "BUFF") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_OR);
			else if (strcmp(func_name, "DFF") == 0) bind_gate_function(&netlist->bb, current_gate, GATE_DFF_P);

			link_pins(&netlist->bb, current_gate, in_ids, in_count);

			for (uint32_t i = 0; i < in_count; i++)
				{
				uint32_t nid = in_ids[i];
				netlist->bb.adj_array[netlist->bb.net_adj_offsets[nid] + netlist->bb.net_adj_counts[nid]] = current_gate;
				netlist->bb.net_adj_counts[nid]++;
				}

			current_gate++;
			}

		}

	if (finalize_fastpath_regions(&netlist->bb) != 0)
		{
		fclose(fp);
		for (uint32_t i = 0; i < state.entry_count; i++)
			{
			free(state.entries[i].name);
			}

		free(state.entries);
		destroy_netlist(netlist);
		return -1;
		}

	fclose(fp);
	for (uint32_t i = 0; i < state.entry_count; i++)
		{
		free(state.entries[i].name);
		}

	free(state.entries);
	return 0;
	}

void destroy_netlist(BenchNetlist* netlist)
	{
	destroy_breadboard(&netlist->bb);
	free(netlist->pi_nets);
	free(netlist->po_nets);
	}
