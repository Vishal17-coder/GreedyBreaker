package com.greedybreaker.model;

import jakarta.persistence.*;

@Entity
@Table(name = "forensic_reports")
public class ForensicReportEntity {

    @Id
    @Column(name = "id", length = 64, nullable = false)
    private String id;

    @OneToOne(fetch = FetchType.LAZY)
    @JoinColumn(name = "execution_id", nullable = false)
    private ExperimentExecution execution;

    @Column(name = "divergence_step_index", nullable = false)
    private long divergenceStepIndex = -1;

    @Column(name = "critical_greedy_action", columnDefinition = "TEXT", nullable = false)
    private String criticalGreedyAction;

    @Column(name = "optimal_alternative_action", columnDefinition = "TEXT", nullable = false)
    private String optimalAlternativeAction;

    @Column(name = "causal_consequence", columnDefinition = "TEXT", nullable = false)
    private String causalConsequence;

    @Column(name = "evidence_confidence", length = 64, nullable = false)
    private String evidenceConfidence;

    @Column(name = "trace_steps_json", columnDefinition = "TEXT", nullable = false)
    private String traceStepsJson;

    @Column(name = "instance_data_json", columnDefinition = "TEXT")
    private String instanceDataJson;

    @Column(name = "greedy_strategy", length = 128)
    private String greedyStrategy;

    @Column(name = "greedy_feasible")
    private Boolean greedyFeasible;

    @Column(name = "greedy_solution", columnDefinition = "TEXT")
    private String greedySolution;

    @Column(name = "greedy_objective")
    private Double greedyObjective;

    @Column(name = "greedy_items_json", columnDefinition = "TEXT")
    private String greedyItemsJson;

    @Column(name = "optimal_method", length = 255)
    private String optimalMethod;

    @Column(name = "oracle_confidence", length = 64)
    private String oracleConfidence;

    @Column(name = "optimal_solution", columnDefinition = "TEXT")
    private String optimalSolution;

    @Column(name = "optimal_objective")
    private Double optimalObjective;

    @Column(name = "oracle_items_json", columnDefinition = "TEXT")
    private String oracleItemsJson;

    @Column(name = "verification_status", length = 64)
    private String verificationStatus;

    @Column(name = "absolute_gap")
    private Double absoluteGap;

    @Column(name = "relative_gap")
    private Double relativeGap;

    @Column(name = "failure_percent")
    private Double failurePercent;

    @Column(name = "minimality_status", length = 255)
    private String minimalityStatus;

    public ForensicReportEntity() {}

    // Getters and Setters
    public String getId() { return id; }
    public void setId(String id) { this.id = id; }

    public ExperimentExecution getExecution() { return execution; }
    public void setExecution(ExperimentExecution execution) { this.execution = execution; }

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

    public String getTraceStepsJson() { return traceStepsJson; }
    public void setTraceStepsJson(String traceStepsJson) { this.traceStepsJson = traceStepsJson; }

    public String getInstanceDataJson() { return instanceDataJson; }
    public void setInstanceDataJson(String instanceDataJson) { this.instanceDataJson = instanceDataJson; }

    public String getGreedyStrategy() { return greedyStrategy; }
    public void setGreedyStrategy(String greedyStrategy) { this.greedyStrategy = greedyStrategy; }

    public Boolean getGreedyFeasible() { return greedyFeasible; }
    public void setGreedyFeasible(Boolean greedyFeasible) { this.greedyFeasible = greedyFeasible; }

    public String getGreedySolution() { return greedySolution; }
    public void setGreedySolution(String greedySolution) { this.greedySolution = greedySolution; }

    public Double getGreedyObjective() { return greedyObjective; }
    public void setGreedyObjective(Double greedyObjective) { this.greedyObjective = greedyObjective; }

    public String getGreedyItemsJson() { return greedyItemsJson; }
    public void setGreedyItemsJson(String greedyItemsJson) { this.greedyItemsJson = greedyItemsJson; }

    public String getOptimalMethod() { return optimalMethod; }
    public void setOptimalMethod(String optimalMethod) { this.optimalMethod = optimalMethod; }

    public String getOracleConfidence() { return oracleConfidence; }
    public void setOracleConfidence(String oracleConfidence) { this.oracleConfidence = oracleConfidence; }

    public String getOptimalSolution() { return optimalSolution; }
    public void setOptimalSolution(String optimalSolution) { this.optimalSolution = optimalSolution; }

    public Double getOptimalObjective() { return optimalObjective; }
    public void setOptimalObjective(Double optimalObjective) { this.optimalObjective = optimalObjective; }

    public String getOracleItemsJson() { return oracleItemsJson; }
    public void setOracleItemsJson(String oracleItemsJson) { this.oracleItemsJson = oracleItemsJson; }

    public String getVerificationStatus() { return verificationStatus; }
    public void setVerificationStatus(String verificationStatus) { this.verificationStatus = verificationStatus; }

    public Double getAbsoluteGap() { return absoluteGap; }
    public void setAbsoluteGap(Double absoluteGap) { this.absoluteGap = absoluteGap; }

    public Double getRelativeGap() { return relativeGap; }
    public void setRelativeGap(Double relativeGap) { this.relativeGap = relativeGap; }

    public Double getFailurePercent() { return failurePercent; }
    public void setFailurePercent(Double failurePercent) { this.failurePercent = failurePercent; }

    public String getMinimalityStatus() { return minimalityStatus; }
    public void setMinimalityStatus(String minimalityStatus) { this.minimalityStatus = minimalityStatus; }
}
