#include <gtest/gtest.h>
#include <cmath>
#include <limits>
#include "greedybreaker/core/sha256.hpp"
#include "greedybreaker/serialization/json_adapters.hpp"
#include "greedybreaker/search/search_result.hpp"

using namespace greedybreaker::core;
using namespace greedybreaker::search;

TEST(SerializationTest, ObjectiveDirectionRoundtrip) {
    nlohmann::json j_min = ObjectiveDirection::MINIMIZE;
    EXPECT_EQ(j_min.get<std::string>(), "MINIMIZE");
    EXPECT_EQ(j_min.get<ObjectiveDirection>(), ObjectiveDirection::MINIMIZE);

    nlohmann::json j_max = ObjectiveDirection::MAXIMIZE;
    EXPECT_EQ(j_max.get<std::string>(), "MAXIMIZE");
    EXPECT_EQ(j_max.get<ObjectiveDirection>(), ObjectiveDirection::MAXIMIZE);
}

TEST(SerializationTest, DecisionTraceRoundtrip) {
    DecisionTrace trace;
    DecisionStep step0;
    step0.step_index = 0;
    step0.action_description = "Pick coin 4";
    step0.heuristic_rule = "Largest coin <= remaining target";
    step0.candidates_considered.push_back({"coin_4", 4.0, true, "Valid"});
    step0.candidates_considered.push_back({"coin_3", 3.0, true, "Valid"});
    step0.state_before = "Target: 6";
    step0.state_after = "Target: 2";
    step0.cumulative_objective = 1.0;
    trace.add_step(step0);

    nlohmann::json j = trace;
    EXPECT_TRUE(j.contains("steps"));
    EXPECT_EQ(j["total_steps"], 1);

    auto deserialized = j.get<DecisionTrace>();
    EXPECT_EQ(deserialized.size(), 1);
    EXPECT_EQ(deserialized.step_at(0).action_description, "Pick coin 4");
    EXPECT_EQ(deserialized.step_at(0).candidates_considered.size(), 2);
}

TEST(SerializationTest, VerificationResultRoundtrip) {
    VerificationResult vr;
    vr.status = VerificationStatus::OPTIMALITY_FAILURE;
    vr.is_counterexample = true;
    vr.greedy_value = 3.0;
    vr.optimal_value = 2.0;
    vr.absolute_gap = 1.0;
    vr.relative_gap = 1.5;
    vr.failure_percent = 50.0;
    vr.summary = "Greedy failed";

    nlohmann::json j = vr;
    EXPECT_EQ(j["status"], "OPTIMALITY_FAILURE");
    EXPECT_EQ(j["is_counterexample"], true);

    auto deserialized = j.get<VerificationResult>();
    EXPECT_EQ(deserialized.status, VerificationStatus::OPTIMALITY_FAILURE);
    EXPECT_TRUE(deserialized.is_counterexample);
    EXPECT_DOUBLE_EQ(deserialized.absolute_gap, 1.0);
}

TEST(SerializationTest, SearchResultLegacyCoverageAliasDeserializesToSampled) {
    nlohmann::json legacy{
        {"experiment_id", "exp_legacy"},
        {"problem_type", "coin_change"},
        {"strategy_id", "largest_first"},
        {"oracle_id", "dp_exact"},
        {"mode", "WORST"},
        {"strategy", "RANDOMIZED"},
        {"coverage", "RANDOMIZED_SAMPLE"},
        {"estimated_space_size", 1000},
        {"instances_evaluated", 250},
        {"coverage_ratio", 0.25},
        {"has_counterexample", false}
    };
    auto r = legacy.get<SearchResult>();
    EXPECT_EQ(r.coverage, SearchCoverage::SAMPLED);
    EXPECT_EQ(r.mode, SearchMode::WORST);
    EXPECT_EQ(r.strategy, SearchStrategy::RANDOMIZED);
    EXPECT_EQ(r.estimated_space_size, 1000ULL);
    EXPECT_EQ(r.instances_evaluated, 250ULL);
    EXPECT_DOUBLE_EQ(r.coverage_ratio, 0.25);

    nlohmann::json modern{
        {"coverage", "SAMPLED"},
        {"space_size", 500},
        {"evaluated", 100},
        {"coverage_fraction", 0.2}
    };
    auto r2 = modern.get<SearchResult>();
    EXPECT_EQ(r2.coverage, SearchCoverage::SAMPLED);
    EXPECT_EQ(r2.estimated_space_size, 500ULL);
    EXPECT_EQ(r2.instances_evaluated, 100ULL);
    EXPECT_DOUBLE_EQ(r2.coverage_ratio, 0.2);
}

TEST(SerializationTest, Sha256MatchesNistTestVectorsAndCanonicalizesJson) {
    // FIPS 180-4 / NIST CAVP standard test vectors
    EXPECT_EQ(sha256_hex(""),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(sha256_hex("abc"),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

    nlohmann::json a = nlohmann::json::parse(R"({"b": 10.0, "a": {"y": 1.5000, "x": -0.0}})");
    nlohmann::json b = nlohmann::json::parse(R"({"a": {"x": 0, "y": 1.5}, "b": 10})");
    EXPECT_EQ(canonical_json(a), "{\"a\":{\"x\":0,\"y\":1.5},\"b\":10}");
    EXPECT_EQ(canonical_json(a), canonical_json(b));
    EXPECT_EQ(sha256_hex(canonical_json(a)), sha256_hex(canonical_json(b)));

    // Control characters escape uppercase matching Jackson ObjectMapper (\u001F), and Feasibility null inf roundtrips safely
    nlohmann::json ctrl{{"msg", std::string("a\x1f" "b")}};
    EXPECT_EQ(canonical_json(ctrl), "{\"msg\":\"a\\u001Fb\"}");

    VerificationResult feas;
    feas.status = VerificationStatus::FEASIBILITY_FAILURE;
    feas.is_counterexample = true;
    feas.greedy_value = std::numeric_limits<double>::infinity();
    feas.optimal_value = 2.0;
    feas.absolute_gap = std::numeric_limits<double>::infinity();
    feas.relative_gap = std::numeric_limits<double>::infinity();
    feas.failure_percent = 100.0;
    nlohmann::json feas_json = feas;
    auto feas_back = feas_json.get<VerificationResult>();
    EXPECT_TRUE(feas_back.is_counterexample);
    EXPECT_TRUE(std::isinf(feas_back.absolute_gap));
}
