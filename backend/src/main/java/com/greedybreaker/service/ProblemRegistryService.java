package com.greedybreaker.service;

import com.greedybreaker.dto.response.ProblemMetadataDTO;
import com.greedybreaker.model.enums.ProblemType;
import org.springframework.stereotype.Service;

import java.util.ArrayList;
import java.util.List;
import java.util.Optional;

@Service
public class ProblemRegistryService {

    private final List<ProblemMetadataDTO> problems = new ArrayList<>();

    public ProblemRegistryService() {
        initProblems();
    }

    private void initProblems() {
        // 1. Coin Change
        problems.add(new ProblemMetadataDTO(
                ProblemType.COIN_CHANGE.getId(),
                "Coin Change (Fewest Coins)",
                "Find the minimum number of coins to make change for a target value.",
                "MINIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("largest_denomination_first", "Largest Denomination First", true)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("dp_exact", "Dynamic Programming Unbounded Knapsack O(K*T)", "EXACT", true),
                        new ProblemMetadataDTO.OracleInfo("bfs_exact", "Breadth-First Search Exact Shortest Path", "EXACT", false)
                )
        ));

        // 2. 0/1 Knapsack
        problems.add(new ProblemMetadataDTO(
                ProblemType.KNAPSACK_01.getId(),
                "0/1 Knapsack Problem",
                "Maximize total value of items placed in knapsack without exceeding capacity.",
                "MAXIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("value_density_descending", "Value Density Descending (v_i / w_i)", true),
                        new ProblemMetadataDTO.StrategyInfo("density_or_best_item", "Density Descending or Best Single Item (1/2-Approx)", false),
                        new ProblemMetadataDTO.StrategyInfo("max_value_first", "Max Value First", false),
                        new ProblemMetadataDTO.StrategyInfo("min_weight_first", "Min Weight First", false)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("dp_exact", "Dynamic Programming 2D Table O(N*W)", "EXACT", true),
                        new ProblemMetadataDTO.OracleInfo("exhaustive_exact", "Exhaustive Subset Search O(2^N)", "EXACT", false)
                )
        ));

        // 3. Activity Selection
        problems.add(new ProblemMetadataDTO(
                ProblemType.ACTIVITY_SELECTION.getId(),
                "Activity Selection Problem",
                "Maximize the count of non-overlapping activities scheduled in a single room.",
                "MAXIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("earliest_finish_time", "Earliest Finish Time (Optimal Heuristic)", true),
                        new ProblemMetadataDTO.StrategyInfo("shortest_interval", "Shortest Interval Duration (Breakable Heuristic)", false),
                        new ProblemMetadataDTO.StrategyInfo("earliest_start_time", "Earliest Start Time (Breakable Heuristic)", false)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("dp_exact", "Interval Scheduling DP O(N log N)", "EXACT", true),
                        new ProblemMetadataDTO.OracleInfo("exhaustive_exact", "Exhaustive Compatibility Search O(2^N)", "EXACT", false)
                )
        ));

        // 4. Fractional Knapsack
        problems.add(new ProblemMetadataDTO(
                ProblemType.FRACTIONAL_KNAPSACK.getId(),
                "Fractional Knapsack Problem",
                "Maximize value where arbitrary fractions of items may be selected.",
                "MAXIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("value_density_descending", "Value Density Descending (Optimal Heuristic)", true),
                        new ProblemMetadataDTO.StrategyInfo("max_value_first", "Max Value First (Breakable Heuristic)", false),
                        new ProblemMetadataDTO.StrategyInfo("min_weight_first", "Min Weight First (Breakable Heuristic)", false)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("continuous_lp_exact", "Weighted-Median Lagrangian + LP Duality O(N)", "EXACT", true)
                )
        ));

        // 5. Huffman Coding
        problems.add(new ProblemMetadataDTO(
                ProblemType.HUFFMAN_CODING.getId(),
                "Optimal Prefix Code (Huffman Coding)",
                "Minimize expected code length for symbol transmission.",
                "MINIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("standard_huffman", "Standard Two-Lowest Frequency Merge (Optimal Heuristic)", true),
                        new ProblemMetadataDTO.StrategyInfo("shannon_fano", "Shannon-Fano Top-Down Cumulative Split (Breakable Heuristic)", false)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("subset_dp_exact", "Exact Minimum-Cost Prefix Tree Subset DP O(3^N), N <= 14", "EXACT", true)
                )
        ));

        // 6. Set Cover
        problems.add(new ProblemMetadataDTO(
                ProblemType.SET_COVER.getId(),
                "Set Cover Problem",
                "Select the minimum number of subsets whose union covers the entire universe.",
                "MINIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("max_newly_covered", "Max Newly Covered Elements (Greedy)", true)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("subset_dp_exact", "Universe Bitmask Shortest-Path BFS O(M * 2^U), U <= 20", "EXACT", true),
                        new ProblemMetadataDTO.OracleInfo("exhaustive_exact", "Exhaustive 2^M Subset Enumeration", "EXACT", false)
                )
        ));

        // 7. Bin Packing
        problems.add(new ProblemMetadataDTO(
                ProblemType.BIN_PACKING.getId(),
                "Bin Packing Problem",
                "Pack all items into the minimum number of fixed-capacity bins.",
                "MINIMIZE",
                List.of(
                        new ProblemMetadataDTO.StrategyInfo("first_fit_decreasing", "First Fit Decreasing (FFD)", true),
                        new ProblemMetadataDTO.StrategyInfo("best_fit_decreasing", "Best Fit Decreasing (BFD)", false),
                        new ProblemMetadataDTO.StrategyInfo("first_fit", "First Fit (Online)", false),
                        new ProblemMetadataDTO.StrategyInfo("next_fit", "Next Fit (Online)", false)
                ),
                List.of(
                        new ProblemMetadataDTO.OracleInfo("held_karp_exact", "Exact Subset DP O(N * 2^N), N <= 16", "EXACT", true),
                        new ProblemMetadataDTO.OracleInfo("exhaustive_exact", "Exhaustive Partition Search (N <= 10)", "EXACT", false)
                )
        ));
    }

    public List<ProblemMetadataDTO> listAllProblems() {
        return problems;
    }

    public Optional<ProblemMetadataDTO> findProblemById(String problemId) {
        return problems.stream()
                .filter(p -> p.getId().equalsIgnoreCase(problemId))
                .findFirst();
    }
}
