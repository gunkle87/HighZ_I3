#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <windows.h>
#include <psapi.h>
#include "../includes/highz.h"
#include "../tools/iscas_parser.h"

typedef struct RunConfig
	{
	uint8_t mode;
	const char* phase_label;
	} RunConfig;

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

static const char* phase_label_for_mode(uint8_t mode)
	{
	if (mode == FASTPATH_ON || mode == FASTPATH_ON_VERIFY)
		{
		return "PHASE_5_REBUILD_PASS2";
		}

	return "PHASE_3_REBUILD_BASELINE";
	}

static uint8_t parse_fastpath_mode(const char* token)
	{
	if (!token)
		{
		return FASTPATH_OFF;
		}

	if (_stricmp(token, "off") == 0)
		{
		return FASTPATH_OFF;
		}

	if (_stricmp(token, "on") == 0)
		{
		return FASTPATH_ON;
		}

	if (_stricmp(token, "verify") == 0)
		{
		return FASTPATH_ON_VERIFY;
		}

	return FASTPATH_OFF;
	}

static uint8_t is_verify_mode(uint8_t mode)
	{
	return (uint8_t)(mode == FASTPATH_ON_VERIFY);
	}

static const char* mode_name_for_mode(uint8_t mode)
	{
	if (mode == FASTPATH_ON)
		{
		return "ON";
		}

	if (mode == FASTPATH_ON_VERIFY)
		{
		return "ON_VERIFY";
		}

	return "OFF";
	}

static const char* history_log_for_mode(uint8_t mode)
	{
	return is_verify_mode(mode) ? "tests/verify_history.log" : "tests/bench_history.log";
	}

static RunConfig resolve_run_config(int argc, char** argv)
	{
	RunConfig cfg;
	cfg.mode = FASTPATH_OFF;
	cfg.phase_label = phase_label_for_mode(cfg.mode);
	for (int i = 2; i < argc; i++)
		{
		const char* arg = argv[i];
		if (strncmp(arg, "--fastpath=", 11) == 0)
			{
			cfg.mode = parse_fastpath_mode(arg + 11);
			cfg.phase_label = phase_label_for_mode(cfg.mode);
			}
		}

	if (cfg.mode == FASTPATH_OFF)
		{
		const char* env = getenv("HIGHZ_FASTPATH_MODE");
		if (env && env[0] != '\0')
			{
			cfg.mode = parse_fastpath_mode(env);
			cfg.phase_label = phase_label_for_mode(cfg.mode);
			}
		}

	return cfg;
	}

static void ensure_phase_header(const char* log_path, const char* phase_label)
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

	if (strcmp(last_header, phase_label) != 0)
		{
		FILE* log = fopen(log_path, "a");
		if (log)
			{
			time_t now = time(NULL);
			struct tm* t = localtime(&now);
			char time_str[64];
			strftime(time_str, sizeof(time_str), "%m/%d/%Y, %I:%M %p", t);
			fprintf(log, "\n## %s (%s)\n", phase_label, time_str);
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
	{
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
			if (p) sscanf(p + 1, " %le ", &tel->baseline_geps);
			p = strchr(p + 1, '|');
			if (!p) continue;
			p = strchr(p + 1, '|');
			if (p) sscanf(p + 1, " %lf ", &tel->baseline_icf);
			break;
			}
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
	{
	uint32_t total_fanin = 0;
	tel->max_fanin = 0;
	for (uint32_t i = 0; i < bb->gate_count; i++)
		{
		uint32_t fi = bb->gate_input_counts[i];
		total_fanin += fi;
		if (fi > tel->max_fanin) tel->max_fanin = fi;
		{
		uint8_t type = bb->gate_types[i];
		if (type == GATE_DFF_P || type == GATE_DFF_N || type == GATE_DFF_AR)
			{
			tel->ff_count++;
			}
		}
		}

	tel->avg_fanin = bb->gate_count > 0 ? (double)total_fanin / bb->gate_count : 0;
	}

	{
	uint32_t total_fanout = 0;
	tel->max_fanout = 0;
	for (uint32_t i = 0; i < bb->net_count; i++)
		{
		uint32_t fo = bb->net_adj_counts[i];
		total_fanout += fo;
		if (fo > tel->max_fanout) tel->max_fanout = fo;
		}

	tel->avg_fanout = bb->net_count > 0 ? (double)total_fanout / bb->net_count : 0;
	}

	{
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

			{
			uint32_t new_level = max_in_level + 1;
			if (new_level > gate_levels[i])
				{
				uint32_t out_net = bb->gate_output_nets[i];
				gate_levels[i] = new_level;
				if (new_level > net_levels[out_net]) net_levels[out_net] = new_level;
				changed = 1;
				}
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
	}

static void apply_primary_inputs(BenchNetlist* netlist, const uint8_t* pi_values)
	{
	for (uint32_t i = 0; i < netlist->pi_count; i++)
		{
		uint32_t nid = netlist->pi_nets[i];
		uint8_t val = pi_values[i];
		if (netlist->bb.net_melt[nid].physical != val)
			{
			netlist->bb.net_melt[nid].physical = val;
			trigger_net(&netlist->bb, nid);
			}
		}
	}

static void run_clock_if_needed(BenchNetlist* netlist)
	{
	if (!netlist->has_sequential)
		{
		return;
		}

	{
	uint32_t nid = netlist->global_clk_net;
	netlist->bb.net_melt[nid].physical = STATE_S_HIGH;
	trigger_net(&netlist->bb, nid);
	while (netlist->bb.current_top > 0)
		{
		step_delta(&netlist->bb);
		}

	netlist->bb.net_melt[nid].physical = STATE_S_LOW;
	trigger_net(&netlist->bb, nid);
	}
	}

static void run_until_quiescent(BenchNetlist* netlist)
	{
	while (netlist->bb.current_top > 0)
		{
		step_delta(&netlist->bb);
		}
	}

static int compare_outputs(BenchNetlist* ref, BenchNetlist* dut, FILE* diag, int vector_idx)
	{
	uint32_t mismatch_count = 0;
	uint32_t max_report = 16;
	for (uint32_t i = 0; i < ref->po_count; i++)
		{
		uint32_t net_ref = ref->po_nets[i];
		uint32_t net_dut = dut->po_nets[i];
		uint8_t v_ref = ref->bb.net_melt[net_ref].physical;
		uint8_t v_dut = dut->bb.net_melt[net_dut].physical;
		if (v_ref != v_dut)
			{
			if (mismatch_count < max_report)
				{
				fprintf(diag, "vector=%d po_idx=%u net_ref=%u net_dut=%u expected=%u actual=%u\n", vector_idx, i, net_ref, net_dut, v_ref, v_dut);
				}

			mismatch_count++;
			}
		}

	return (mismatch_count == 0) ? 0 : (int)mismatch_count;
	}

int main(int argc, char** argv)
	{
	RunConfig run_cfg;
	BenchNetlist netlist;
	BenchNetlist ref_netlist;
	int verify_enabled;
	BenchmarkTelemetry tel;
	const int num_vectors = 10000;
	double* vector_durations;
	uint8_t* pi_values;
	uint8_t* prev_states;
	FILE* verify_diag = NULL;
	int verify_mismatch = 0;
	int verify_vector = -1;

	if (argc < 2)
		{
		printf("Usage: %s <benchmark.bench> [--fastpath=off|verify|on]\n", argv[0]);
		return 1;
		}

	run_cfg = resolve_run_config(argc, argv);
	if (parse_bench_file(argv[1], &netlist) != 0)
		{
		printf("Error: Failed to parse %s\n", argv[1]);
		return 1;
		}

	set_fastpath_mode(&netlist.bb, run_cfg.mode);
	memset(&ref_netlist, 0, sizeof(ref_netlist));
	verify_enabled = is_verify_mode(run_cfg.mode);
	if (verify_enabled)
		{
		if (parse_bench_file(argv[1], &ref_netlist) != 0)
			{
			printf("Error: Failed to parse reference netlist %s\n", argv[1]);
			destroy_netlist(&netlist);
			return 1;
			}

		set_fastpath_mode(&ref_netlist.bb, FASTPATH_OFF);
		verify_diag = fopen("tests/fastpath_verify_mismatch.log", "w");
		if (!verify_diag)
			{
			printf("Error: Failed to open tests/fastpath_verify_mismatch.log\n");
			destroy_netlist(&ref_netlist);
			destroy_netlist(&netlist);
			return 1;
			}

		fprintf(verify_diag, "# ON_VERIFY diagnostics for %s\n", argv[1]);
		}

	memset(&tel, 0, sizeof(tel));
	calculate_static_metrics(&netlist, &tel);
	load_baseline(argv[1], &tel);
	vector_durations = malloc(num_vectors * sizeof(double));
	pi_values = malloc(netlist.pi_count * sizeof(uint8_t));
	prev_states = malloc(netlist.bb.net_count * sizeof(uint8_t));
	if (!vector_durations || !pi_values || !prev_states)
		{
		printf("Error: allocation failure during benchmark setup.\n");
		free(vector_durations);
		free(pi_values);
		free(prev_states);
		if (verify_diag) fclose(verify_diag);
		if (verify_enabled) destroy_netlist(&ref_netlist);
		destroy_netlist(&netlist);
		return 1;
		}

	for (uint32_t i = 0; i < netlist.bb.net_count; i++)
		{
		prev_states[i] = netlist.bb.net_melt[i].physical;
		}

	{
	LARGE_INTEGER freq;
	LARGE_INTEGER start;
	LARGE_INTEGER end;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&start);
	srand(42);
	for (int v = 0; v < num_vectors; v++)
		{
		LARGE_INTEGER v_start;
		LARGE_INTEGER v_end;
		QueryPerformanceCounter(&v_start);
		for (uint32_t i = 0; i < netlist.pi_count; i++)
			{
			pi_values[i] = (rand() % 2) ? STATE_S_HIGH : STATE_S_LOW;
			}

		apply_primary_inputs(&netlist, pi_values);
		if (verify_enabled) apply_primary_inputs(&ref_netlist, pi_values);
		run_clock_if_needed(&netlist);
		if (verify_enabled) run_clock_if_needed(&ref_netlist);
		run_until_quiescent(&netlist);
		if (verify_enabled)
			{
			run_until_quiescent(&ref_netlist);
			verify_mismatch = compare_outputs(&ref_netlist, &netlist, verify_diag, v);
			if (verify_mismatch != 0)
				{
				verify_vector = v;
				break;
				}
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

		if (verify_diag)
			{
			if (verify_mismatch == 0)
				{
				fprintf(verify_diag, "PASS: no mismatches across %d vectors\n", num_vectors);
				}
			else
				{
				fprintf(verify_diag, "FAIL: mismatch_count=%d first_vector=%d\n", verify_mismatch, verify_vector);
				}

			fclose(verify_diag);
			verify_diag = NULL;
			}

		if (verify_mismatch != 0)
			{
			printf("FASTPATH_ON_VERIFY mismatch at vector %d. See tests/fastpath_verify_mismatch.log\n", verify_vector);
			free(vector_durations);
			free(pi_values);
			free(prev_states);
			if (verify_enabled) destroy_netlist(&ref_netlist);
			destroy_netlist(&netlist);
			return 2;
			}

		QueryPerformanceCounter(&end);
		tel.total_time_sec = (double)(end.QuadPart - start.QuadPart) / freq.QuadPart;
	}

	{
	double total_ns = tel.total_time_sec * 1.0e9;
	PROCESS_MEMORY_COUNTERS pmc;
	if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
		{
		tel.max_rss_kb = (long)(pmc.PeakWorkingSetSize / 1024);
		}

	if (tel.total_time_sec <= 0) tel.total_time_sec = 0.000001;
	tel.geps = (double)netlist.bb.total_gate_evals / tel.total_time_sec;
	tel.efficiency = tel.geps;
	tel.event_density = tel.gate_count > 0 ? (double)tel.total_events / ((double)tel.gate_count * num_vectors) : 0;
	tel.latency_us = (tel.total_time_sec / num_vectors) * 1000000.0;
	tel.avg_convergence = (double)netlist.bb.total_delta_cycles / num_vectors;
	tel.internal_cost_ns = (tel.total_time_sec * 1.0e9) / (double)netlist.bb.total_gate_evals;
	if (tel.baseline_geps > 0) tel.delta_geps_pct = ((tel.geps - tel.baseline_geps) / tel.baseline_geps) * 100.0;
	if (tel.baseline_icf > 0) tel.delta_icf_pct = ((tel.internal_cost_ns - tel.baseline_icf) / tel.baseline_icf) * 100.0;
	qsort(vector_durations, num_vectors, sizeof(double), compare_doubles);
	tel.pMin = vector_durations[0];
	tel.p50 = vector_durations[5000];
	tel.p95 = vector_durations[9500];
	tel.p99 = vector_durations[9900];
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
	printf("FastPath Mode: %s\n", mode_name_for_mode(run_cfg.mode));
	printf("FastPath Circuit Enabled: %s, Admissible Coverage: %.2f%% (%u/%u)\n",
		netlist.bb.fastpath_circuit_enabled ? "YES" : "NO",
		(double)netlist.bb.fastpath_admissible_coverage_bp / 100.0,
		netlist.bb.fastpath_admissible_gate_count,
		netlist.bb.gate_count);
	{
	double engage_pct = (netlist.bb.fastpath_candidate_deltas > 0)
		? (100.0 * (double)netlist.bb.fastpath_engaged_deltas / (double)netlist.bb.fastpath_candidate_deltas)
		: 0.0;
	printf("FastPath Engagement: regions=%u, candidate_deltas=%llu, engaged_deltas=%llu (%.2f%%), candidate_regions=%llu, engaged_regions=%llu, max_scheduled_gates=%u\n",
		netlist.bb.fastpath_region_count,
		(unsigned long long)netlist.bb.fastpath_candidate_deltas,
		(unsigned long long)netlist.bb.fastpath_engaged_deltas,
		engage_pct,
		(unsigned long long)netlist.bb.fastpath_candidate_regions,
		(unsigned long long)netlist.bb.fastpath_engaged_regions,
		netlist.bb.fastpath_max_scheduled_gates);
	printf("FastPath Skips: low_active=%llu, no_region_min=%llu, no_engage_after_boundary=%llu, global_min_engage=%u\n",
		(unsigned long long)netlist.bb.fastpath_skip_low_active,
		(unsigned long long)netlist.bb.fastpath_skip_no_region_meets_min,
		(unsigned long long)netlist.bb.fastpath_skip_no_engage_after_boundary,
		netlist.bb.fastpath_global_min_engage_schedule);
	}

	{
	const char* history_path = history_log_for_mode(run_cfg.mode);
	const char* mode_name = mode_name_for_mode(run_cfg.mode);
	FILE* log;
	const char* filename;
	ensure_phase_header(history_path, run_cfg.phase_label);
	log = fopen(history_path, "a");
	if (log)
		{
		filename = strrchr(argv[1], '/');
		if (!filename) filename = strrchr(argv[1], '\\');
		filename = filename ? filename + 1 : argv[1];
		fprintf(log, "| %s (%s) | %u | %.2e | %+.2f%% | %.2f | %+.2f%% | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f |\n",
			filename, mode_name, tel.gate_count, tel.geps, tel.delta_geps_pct, tel.internal_cost_ns, tel.delta_icf_pct,
			(double)netlist.bb.total_delta_cycles / num_vectors, (double)netlist.bb.total_gate_evals / num_vectors,
			tel.pMin, tel.p50, tel.p95, tel.p99, tel.pMax);
		fclose(log);
		}
	}
	}

	free(vector_durations);
	free(pi_values);
	free(prev_states);
	if (verify_enabled) destroy_netlist(&ref_netlist);
	destroy_netlist(&netlist);
	return 0;
	}
