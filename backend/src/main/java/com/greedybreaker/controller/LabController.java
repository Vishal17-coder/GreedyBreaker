package com.greedybreaker.controller;

import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.dto.request.ComplexityLabRequest;
import com.greedybreaker.dto.request.RatioHuntRequest;
import com.greedybreaker.service.EngineProcessSupervisor;
import jakarta.validation.Valid;
import java.util.LinkedHashMap;
import java.util.Map;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

@RestController
@RequestMapping("/api/v1/labs")
public class LabController {

    private static final long LAB_TIMEOUT_MS = 25_000L;

    private final EngineProcessSupervisor engineSupervisor;

    public LabController(EngineProcessSupervisor engineSupervisor) {
        this.engineSupervisor = engineSupervisor;
    }

    @PostMapping("/ratio-hunt")
    public ResponseEntity<JsonNode> ratioHunt(@Valid @RequestBody RatioHuntRequest request) {
        Map<String, Object> cmd = new LinkedHashMap<>();
        cmd.put("schema_version", "2.0");
        cmd.put("command", "ratio_hunt");
        cmd.put("problem_type", request.getProblemType());
        cmd.put("strategy_id", request.getStrategyId());
        cmd.put("n", request.getN());
        cmd.put("scale_bound", request.getScaleBound());
        cmd.put("restarts", request.getRestarts());
        cmd.put("steps_per_restart", request.getStepsPerRestart());
        cmd.put("seed", request.getSeed());

        JsonNode res = engineSupervisor.executeCommand(cmd, LAB_TIMEOUT_MS);
        return ResponseEntity.ok(res);
    }

    @PostMapping("/complexity")
    public ResponseEntity<JsonNode> complexityLab(@Valid @RequestBody ComplexityLabRequest request) {
        Map<String, Object> cmd = new LinkedHashMap<>();
        cmd.put("schema_version", "2.0");
        cmd.put("command", "complexity_lab");
        cmd.put("problem_type", request.getProblemType());
        cmd.put("strategy_id", request.getStrategyId());
        if (request.getSizes() != null && !request.getSizes().isEmpty()) {
            cmd.put("sizes", request.getSizes());
        }
        cmd.put("repeats", request.getRepeats());
        cmd.put("seed", request.getSeed());

        JsonNode res = engineSupervisor.executeCommand(cmd, LAB_TIMEOUT_MS);
        return ResponseEntity.ok(res);
    }
}
