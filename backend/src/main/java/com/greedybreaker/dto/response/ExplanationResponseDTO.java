package com.greedybreaker.dto.response;

import com.fasterxml.jackson.annotation.JsonProperty;
import com.greedybreaker.model.enums.ExperimentStatus;
import java.util.List;

public class ExplanationResponseDTO {

    @JsonProperty("experiment_id")
    private String experimentId;

    @JsonProperty("problem_type")
    private String problemType;

    @JsonProperty("status")
    private ExperimentStatus status;

    @JsonProperty("explanation")
    private String explanation;

    @JsonProperty("sections")
    private List<String> sections;

    @JsonProperty("source")
    private String source;

    @JsonProperty("disclaimer")
    private String disclaimer;

    public ExplanationResponseDTO() {}

    public ExplanationResponseDTO(
            String experimentId,
            String problemType,
            ExperimentStatus status,
            String explanation,
            List<String> sections,
            String source,
            String disclaimer) {
        this.experimentId = experimentId;
        this.problemType = problemType;
        this.status = status;
        this.explanation = explanation;
        this.sections = sections;
        this.source = source;
        this.disclaimer = disclaimer;
    }

    public String getExperimentId() { return experimentId; }
    public void setExperimentId(String experimentId) { this.experimentId = experimentId; }

    public String getProblemType() { return problemType; }
    public void setProblemType(String problemType) { this.problemType = problemType; }

    public ExperimentStatus getStatus() { return status; }
    public void setStatus(ExperimentStatus status) { this.status = status; }

    public String getExplanation() { return explanation; }
    public void setExplanation(String explanation) { this.explanation = explanation; }

    public List<String> getSections() { return sections; }
    public void setSections(List<String> sections) { this.sections = sections; }

    public String getSource() { return source; }
    public void setSource(String source) { this.source = source; }

    public String getDisclaimer() { return disclaimer; }
    public void setDisclaimer(String disclaimer) { this.disclaimer = disclaimer; }
}
