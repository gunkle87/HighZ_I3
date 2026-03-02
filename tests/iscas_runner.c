#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <windows.h>
#include <psapi.h>
#include "../includes/highz.h"
#include "../tools/iscas_parser.h"

#define CURRENT_PHASE "PHASE_3_BIT_VECTORING"

typedef struct BenchmarkTelemetry
	{
	uint32_t gate_count;
	uint32_t net_count;
	uint32_t ff_count;
	double avg_fanin;
	uint32_t max_fanin;
	double avg_fanout;
	uint32_t max_fanout;
	uint32_t logic_depth;

	double geps;
	double efficiency;
	double event_density;
	double latency_us;
	unsigned long long total_events;
	double total_time_sec;
	long max_rss_kb;
	double internal_cost_ns;
	double avg_convergence;
	
	double baseline_geps;
	double baseline_icf;
	double delta_geps_pct;
	double delta_icf_pct;

	double pMin;
	double p50;
	double p95;
	double p99;
	double pMax;
	} BenchmarkTelemetry;

static void trigger_net(Breadboard* bb, uint32_t net_id)
	{
	uint32_t start = bb->net_adj_offsets[net_id];
	uint32_t count = bb->net_adj_counts[net_id];
	for (uint32_t i = 0; i < count; i++)
		{
		uint32_t gate_id = bb->adj_array[start + i];
		if (bb->gate_last_touches[gate_id] != bb->current_tick_id)
			{
			bb->current_stack[bb->current_top++] = gate_id;
			bb->gate_last_touches[gate_id] = bb->current_tick_id;
			}

		}

	}

static int compare_doubles(const void* a, const void* b)
	{
	double arg1 = *(const double*)a;
	double arg2 = *(const double*)b;
	if (arg1 < arg2) return -1;
	if (arg1 > arg2) return 1;
	return 0;
	}

static void ensure_phase_header(const char* log_path)
	{
	FILE* fp = fopen(log_path, "r");
	char last_header[256] = {0};
	if (fp)
		{
		char line[1024];
		while (fgets(line, sizeof(line), fp))
			{
			if (strncmp(line, "## ", 3) == 0)
				{
				char* p = line + 3;
				char* space = strchr(p, ' ');
				size_t len;
				if (space)
					{
					len = space - p;
					}
				else
					{
					len = strlen(p);
					while (len > 0 && (p[len - 1] == '\n' || p[len - 1] == '\r')) len--;
					}

				if (len < sizeof(last_header))
					{
					strncpy(last_header, p, len);
					last_header[len] = '\0';
					}

				}

			}

		fclose(fp);
		}

	if (strcmp(last_header, CURRENT_PHASE) != 0)
		{
		FILE* log = fopen(log_path, "a");
		if (log)
			{
			time_t now = time(NULL);
			struct tm* t = localtime(&now);
			char time_str[64];
			strftime(time_str, sizeof(time_str), "%m/%d/%Y, %I:%M %p", t);
			
			fprintf(log, "\n## %s (%s)\n", CURRENT_PHASE, time_str);
			fprintf(log, "| File | Gates | GEPS | Delta (%%) | ICF | Delta (%%) | AvgDelta | AvgEvents | pMin (us) | p50 (us) | p95 (us) | p99 (us) | pMax (us) |\n");
			fprintf(log, "| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |\n");
			fclose(log);
			}

		}

	}

static void load_baseline(const char* benchmark_name, BenchmarkTelemetry* tel)
	{
	FILE* fp = fopen("tests/bench_archive/baseline_core.md", "r");
	if (!fp) return;

	char line[1024];
	char search_name[256];
	const char* last_slash = strrchr(benchmark_name, '/');
	if (!last_slash) last_slash = strrchr(benchmark_name, '\\');
	strcpy(search_name, last_slash ? last_slash + 1 : benchmark_name);

	while (fgets(line, sizeof(line), fp))
		{
		if (strstr(line, search_name))
			{
			char* p = strchr(line, '|');
			if (!p) continue;
			p = strchr(p + 1, '|');
			if (!p) continue;
			p = strchr(p + 1, '|');
			if (p)
				{
				sscanf(p + 1, " %le ", &tel->baseline_geps);
				}

			p = strchr(p + 1, '|');
			if (!p) continue;
			p = strchr(p + 1, '|');
			if (p)
				{
				sscanf(p + 1, " %lf ", &tel->baseline_icf);
				}

			break;
			}

		}

	fclose(fp);
	}

static void calculate_static_metrics(BenchNetlist* netlist, BenchmarkTelemetry* tel)
	{
	Breadboard* bb = &netlist->bb;
	tel->gate_count = bb->gate_count;
	tel->net_count = bb->net_count;
	tel->ff_count = 0;
	
	uint32_t total_fanin = 0;
	tel->max_fanin = 0;
	for (uint32_t i = 0; i < bb->gate_count; i++)
		{
		uint32_t fi = bb->gate_input_counts[i];
		total_fanin += fi;
		if (fi > tel->max_fanin) tel->max_fanin = fi;
		uint8_t type = bb->gate_types[i];
		if (type == GATE_DFF_P || type == GATE_DFF_N || type == GATE_DFF_AR)
			{
			tel->ff_count++;
			}

		}

	tel->avg_fanin = bb->gate_count > 0 ? (double)total_fanin / bb->gate_count : 0;

	uint32_t total_fanout = 0;
	tel->max_fanout = 0;
	for (uint32_t i = 0; i < bb->net_count; i++)
		{
		uint32_t fo = bb->net_adj_counts[i];
		total_fanout += fo;
		if (fo > tel->max_fanout) tel->max_fanout = fo;
		}

	tel->avg_fanout = bb->net_count > 0 ? (double)total_fanout / bb->net_count : 0;

	uint32_t* gate_levels = calloc(bb->gate_count, sizeof(uint32_t));
	uint32_t* net_levels = calloc(bb->net_count, sizeof(uint32_t));
	int changed = 1;
	while (changed)
		{
		changed = 0;
		for (uint32_t i = 0; i < bb->gate_count; i++)
			{
			uint8_t type = bb->gate_types[i];
			uint32_t max_in_level = 0;
			if (type != GATE_DFF_P && type != GATE_DFF_N && type != GATE_DFF_AR)
				{
				uint32_t count = bb->gate_input_counts[i];
				uint32_t offset = bb->gate_input_offsets[i];
				for (uint32_t j = 0; j < count; j++)
					{
					uint32_t in_net = bb->pin_array[offset + j];
					if (net_levels[in_net] > max_in_level) max_in_level = net_levels[in_net];
					}

				}

			uint32_t new_level = max_in_level + 1;
			if (new_level > gate_levels[i])
				{
				gate_levels[i] = new_level;
				uint32_t out_net = bb->gate_output_nets[i];
				if (new_level > net_levels[out_net])
					{
					net_levels[out_net] = new_level;
					}

				changed = 1;
				}

			}

		}

	tel->logic_depth = 0;
	for (uint32_t i = 0; i < bb->gate_count; i++)
		{
		if (gate_levels[i] > tel->logic_depth) tel->logic_depth = gate_levels[i];
		}

	free(gate_levels);
	free(net_levels);
	}

int main(int argc, char** argv)
	{
	if (argc < 2)
		{
		printf("Usage: %s <benchmark.bench>\n", argv[0]);
		return 1;
		}

	BenchNetlist netlist;
	if (parse_bench_file(argv[1], &netlist) != 0)
		{
		printf("Error: Failed to parse %s\n", argv[1]);
		return 1;
		}

	BenchmarkTelemetry tel;
	memset(&tel, 0, sizeof(tel));
	calculate_static_metrics(&netlist, &tel);
	load_baseline(argv[1], &tel);

	const int num_vectors = 10000;
	tel.total_events = 0;
	double* vector_durations = malloc(num_vectors * sizeof(double));
	
	srand(42);

	uint8_t* prev_states = malloc(netlist.bb.net_count * sizeof(uint8_t));
	for (uint32_t i = 0; i < netlist.bb.net_count; i++)
		{
		prev_states[i] = netlist.bb.net_melt[i].physical;
		}

	LARGE_INTEGER freq, start, end;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&start);

	for (int v = 0; v < num_vectors; v++)
		{
		LARGE_INTEGER v_start, v_end;
		QueryPerformanceCounter(&v_start);

		for (uint32_t i = 0; i < netlist.pi_count; i++)
			{
			uint32_t nid = netlist.pi_nets[i];
			uint8_t val = (rand() % 2) ? STATE_S_HIGH : STATE_S_LOW;
			if (netlist.bb.net_melt[nid].physical != val)
				{
				netlist.bb.net_melt[nid].physical = val;
				trigger_net(&netlist.bb, nid);
				}

			}

		if (netlist.has_sequential)
			{
			uint32_t nid = netlist.global_clk_net;
			netlist.bb.net_melt[nid].physical = STATE_S_HIGH;
			trigger_net(&netlist.bb, nid);
			while (netlist.bb.current_top > 0)
				{
				step_delta(&netlist.bb);
				}

			netlist.bb.net_melt[nid].physical = STATE_S_LOW;
			trigger_net(&netlist.bb, nid);
			}

		while (netlist.bb.current_top > 0)
			{
			step_delta(&netlist.bb);
			}

		QueryPerformanceCounter(&v_end);
		vector_durations[v] = (double)(v_end.QuadPart - v_start.QuadPart) / freq.QuadPart * 1000000.0;

		for (uint32_t i = 0; i < netlist.bb.net_count; i++)
			{
			uint8_t curr = netlist.bb.net_melt[i].physical;
			if (curr != prev_states[i])
				{
				tel.total_events++;
				prev_states[i] = curr;
				}

			}

		}

	QueryPerformanceCounter(&end);
	tel.total_time_sec = (double)(end.QuadPart - start.QuadPart) / freq.QuadPart;
	double total_ns = tel.total_time_sec * 1.0e9;

	PROCESS_MEMORY_COUNTERS pmc;
	if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
		{
		tel.max_rss_kb = (long)(pmc.PeakWorkingSetSize / 1024);
		}

	if (tel.total_time_sec <= 0) tel.total_time_sec = 0.000001;

	tel.geps = (double)netlist.bb.total_gate_evals / tel.total_time_sec;
	tel.efficiency = (double)netlist.bb.total_gate_evals / tel.total_time_sec;
	tel.event_density = tel.gate_count > 0 ? (double)tel.total_events / ((double)tel.gate_count * num_vectors) : 0;
	tel.latency_us = (tel.total_time_sec / num_vectors) * 1000000.0;
	tel.avg_convergence = (double)netlist.bb.total_delta_cycles / num_vectors;
	tel.internal_cost_ns = (tel.total_time_sec * 1.0e9) / (double)netlist.bb.total_gate_evals;

	if (tel.baseline_geps > 0)
		{
		tel.delta_geps_pct = ((tel.geps - tel.baseline_geps) / tel.baseline_geps) * 100.0;
		}

	if (tel.baseline_icf > 0)
		{
		tel.delta_icf_pct = ((tel.internal_cost_ns - tel.baseline_icf) / tel.baseline_icf) * 100.0;
		}

	qsort(vector_durations, num_vectors, sizeof(double), compare_doubles);
	tel.pMin = vector_durations[0];
	tel.p50  = vector_durations[5000];
	tel.p95  = vector_durations[9500];
	tel.p99  = vector_durations[9900];
	tel.pMax = vector_durations[9999];

	printf("Benchmark: %s\n", argv[1]);
	printf("Gates: %u, Nets: %u, FFs: %u\n", tel.gate_count, tel.net_count, tel.ff_count);
	printf("Logic Depth: %u, Latency: %.2fus/vector\n", tel.logic_depth, tel.latency_us);
	printf("Logical Latency: %.2f (Total Delta Cycles)\n", (double)netlist.bb.total_delta_cycles / num_vectors);
	printf("Event Count: %.2f (Total Gates Evaluated)\n", (double)netlist.bb.total_gate_evals / num_vectors);
	printf("CPU Latency: %.2f (Nanoseconds)\n", total_ns / num_vectors);
	printf("Refined ICF: %.2fns/eval (Delta: %+.2f%%)\n", tel.internal_cost_ns, tel.delta_icf_pct);
	printf("GEPS: %.2e (Delta: %+.2f%%), Efficiency: %.2e\n", tel.geps, tel.delta_geps_pct, tel.efficiency);
	printf("Percentiles (us): pMin=%.2f, p50=%.2f, p95=%.2f, p99=%.2f, pMax=%.2f\n", tel.pMin, tel.p50, tel.p95, tel.p99, tel.pMax);
	printf("RSS: %ldKB\n", tel.max_rss_kb);

	ensure_phase_header("tests/bench_history.log");

	FILE* log = fopen("tests/bench_history.log", "a");
	if (log)
		{
		const char* filename = strrchr(argv[1], '/');
		if (!filename) filename = strrchr(argv[1], '\\');
		filename = filename ? filename + 1 : argv[1];

		fprintf(log, "| %s | %u | %.2e | %+.2f%% | %.2f | %+.2f%% | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f |\n", 
				filename, tel.gate_count, tel.geps, tel.delta_geps_pct, tel.internal_cost_ns, tel.delta_icf_pct, 
				(double)netlist.bb.total_delta_cycles / num_vectors, (double)netlist.bb.total_gate_evals / num_vectors,
				tel.pMin, tel.p50, tel.p95, tel.p99, tel.pMax);
		fclose(log);
		}

	free(vector_durations);
	free(prev_states);
	destroy_netlist(&netlist);
	return 0;
	}
