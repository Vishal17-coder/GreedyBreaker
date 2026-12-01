package com.greedybreaker.dto.response;

import com.fasterxml.jackson.annotation.JsonProperty;
import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.dto.engine.EngineOutputDTO;
import java.util.List;

public class ForensicReportDTO {
    @JsonProperty("experiment_id")
    private String experimentId;
    @JsonProperty("problem_type")
    private String problemType;
    @JsonProperty("instance_data")
    private JsonNode instanceData;
    @JsonProperty("greedy_strategy")
    private String greedyStrategy;
    @JsonProperty("greedy_feasible")
    private Boolean greedyFeasible;
    @JsonProperty("greedy_solution")
    private String greedySolution;
    @JsonProperty("greedy_objective")
    private Double greedyObjective;
    @JsonProperty("greedy_items_selected")
    private List<Object> greedyItemsSelected;
    @JsonProperty("optimal_method")
    private String optimalMethod;
    @JsonProperty("oracle_confidence")
    private String oracleConfidence;
    @JsonProperty("optimal_solution")
    private String optimalSolution;
    @JsonProperty("optimal_objective")
    private Double optimalObjective;
    @JsonProperty("oracle_items_selected")
    private List<Object> oracleItemsSelected;
    @JsonProperty("verification_status")
    private String verificationStatus;
    @JsonProperty("absolute_gap")
    private Double absoluteGap;
    @JsonProperty("relative_gap")
    private Double relativeGap;
    @JsonProperty("failure_percent")
    private Double failurePercent;
    @JsonProperty("divergence_step_index")
    private long divergenceStepIndex;
    @JsonProperty("critical_greedy_action")
    private String criticalGreedyAction;
    @JsonProperty("optimal_alternative_action")
    private String optimalAlternativeAction;
    @JsonProperty("causal_consequence")
    private String causalConsequence;
    @JsonProperty("evidence_confidence")
    private String evidenceConfidence;
    @JsonProperty("minimality_status")
    private String minimalityStatus;
    @JsonProperty("greedy_trace")
    private EngineOutputDTO.EngineTrace greedyTrace;

    public ForensicReportDTO() {}

    public String getExperimentId() { return experimentId; }
    public void setExperimentId(String experimentId) { this.experimentId = experimentId; }
    public String getProblemType() { return problemType; }
    public void setProblemType(String problemType) { this.problemType = problemType; }
    public JsonNode getInstanceData() { return instanceData; }
    public void setInstanceData(JsonNode instanceData) { this.instanceData = instanceData; }
    public String getGreedyStrategy() { return greedyStrategy; }
    public void setGreedyStrategy(String greedyStrategy) { this.greedyStrategy = greedyStrategy; }
    public Boolean getGreedyFeasible() { return greedyFeasible; }
    public void setGreedyFeasible(Boolean greedyFeasible) { this.greedyFeasible = greedyFeasible; }
    public String getGreedySolution() { return greedySolution; }
    public void setGreedySolution(String greedySolution) { this.greedySolution = greedySolution; }
    public Double getGreedyObjective() { return greedyObjective; }
    public void setGreedyObjective(Double greedyObjective) { this.greedyObjective = greedyObjective; }
    public List<Object> getGreedyItemsSelected() { return greedyItemsSelected; }
    public void setGreedyItemsSelected(List<Object> greedyItemsSelected) { this.greedyItemsSelected = greedyItemsSelected; }
    public String getOptimalMethod() { return optimalMethod; }
    public void setOptimalMethod(String optimalMethod) { this.optimalMethod = optimalMethod; }
    public String getOracleConfidence() { return oracleConfidence; }
    public void setOracleConfidence(String oracleConfidence) { this.oracleConfidence = oracleConfidence; }
    public String getOptimalSolution() { return optimalSolution; }
    public void setOptimalSolution(String optimalSolution) { this.optimalSolution = optimalSolution; }
    public Double getOptimalObjective() { return optimalObjective; }
    public void setOptimalObjective(Double optimalObjective) { this.optimalObjective = optimalObjective; }
    public List<Object> getOracleItemsSelected() { return oracleItemsSelected; }
    public void setOracleItemsSelected(List<Object> oracleItemsSelected) { this.oracleItemsSelected = oracleItemsSelected; }
    public String getVerificationStatus() { return verificationStatus; }
    public void setVerificationStatus(String verificationStatus) { this.verificationStatus = verificationStatus; }
    public Double getAbsoluteGap() { return absoluteGap; }
    public void setAbsoluteGap(Double absoluteGap) { this.absoluteGap = absoluteGap; }
    public Double getRelativeGap() { return relativeGap; }
    public void setRelativeGap(Double relativeGap) { this.relativeGap = relativeGap; }
    public Double getFailurePercent() { return failurePercent; }
    public void setFailurePercent(Double failurePercent) { this.failurePercent = failurePercent; }
    public long getDivergenceStepIndex() { return divergenceStepIndex; }
    public void setDivergenceStepIndex(long divergenceStepIndex) { this.divergenceStepIndex = divergenceStepIndex; }
    public String getCriticalGreedyAction() { return criticalGreedyAction; }
    public void setCriticalGreedyAction(String criticalGreedyAction) { this.criticalGreedyAction = criticalGreedyAction; }
    public String getOptimalAlternativeAction() { return optimalAlternativeAction; }
    public void setOptimalAlternativeAction(String optimalAlternativeAction) { this.optimalAlternativeAction = optimalAlternativeAction; }
    public String getCausalConsequence() { return causalConsequence; }
    public void setCausalConsequence(String causalConsequence) { this.causalConsequence = causalConsequence; }
    public String getEvidenceConfidence() { return evidenceConfidence; }
    public void setEvidenceConfidence(String evidenceConfidence) { this.evidenceConfidence = evidenceConfidence; }
    public String getMinimalityStatus() { return minimalityStatus; }
    public void setMinimalityStatus(String minimalityStatus) { this.minimalityStatus = minimalityStatus; }
    public EngineOutputDTO.EngineTrace getGreedyTrace() { return greedyTrace; }
    public void setGreedyTrace(EngineOutputDTO.EngineTrace greedyTrace) { this.greedyTrace = greedyTrace; }
}
