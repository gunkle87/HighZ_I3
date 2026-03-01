#ifndef ISCAS_PARSER_H
#define ISCAS_PARSER_H

#include "../includes/highz.h"

typedef struct BenchNetlist
	{
	Breadboard bb;
	uint32_t* pi_nets;
	uint32_t pi_count;
	uint32_t* po_nets;
	uint32_t po_count;
	uint32_t global_clk_net;
	int has_sequential;
	} BenchNetlist;

int parse_bench_file(const char* filename, BenchNetlist* netlist);

void destroy_netlist(BenchNetlist* netlist);

#endif
