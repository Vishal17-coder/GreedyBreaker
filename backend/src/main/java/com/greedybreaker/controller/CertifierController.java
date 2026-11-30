package com.greedybreaker.controller;

import com.fasterxml.jackson.databind.JsonNode;
import com.greedybreaker.dto.request.CoinCertifyRequest;
import com.greedybreaker.dto.request.MatroidCertifyRequest;
import com.greedybreaker.service.EngineProcessSupervisor;
import jakarta.validation.Valid;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.*;

import java.util.LinkedHashMap;
import java.util.Map;

@RestController
@RequestMapping("/api/v1/certify")
public class CertifierController {

    private final EngineProcessSupervisor supervisor;

    public CertifierController(EngineProcessSupervisor supervisor) {
        this.supervisor = supervisor;
    }

    @PostMapping("/coin-system")
    public ResponseEntity<JsonNode> certifyCoinSystem(@Valid @RequestBody CoinCertifyRequest request) {
        Map<String, Object> cmd = new LinkedHashMap<>();
        cmd.put("schema_version", "2.0");
        cmd.put("command", "certify_coin");
        cmd.put("denominations", request.getDenominations());
        return ResponseEntity.ok(supervisor.executeCommand(cmd, 8000L));
    }

    @PostMapping("/matroid")
    public ResponseEntity<JsonNode> certifyMatroid(@Valid @RequestBody MatroidCertifyRequest request) {
        if ((request.getPreset() == null || request.getPreset().isBlank())
                && (request.getGroundSetSize() == null || request.getIndependentSets() == null)) {
            throw new IllegalArgumentException("Either preset or both ground_set_size and independent_sets are required.");
        }
        Map<String, Object> cmd = new LinkedHashMap<>();
        cmd.put("schema_version", "2.0");
        cmd.put("command", "certify_matroid");
        if (request.getPreset() != null && !request.getPreset().isBlank()) {
            cmd.put("preset", request.getPreset().trim());
        }
        if (request.getGroundSetSize() != null) {
            cmd.put("ground_set_size", request.getGroundSetSize());
        }
        if (request.getIndependentSets() != null) {
            cmd.put("independent_sets", request.getIndependentSets());
        }
        if (request.getLabels() != null) {
            cmd.put("labels", request.getLabels());
        }
        cmd.put("seed", request.getSeed() != null ? request.getSeed() : 42L);
        cmd.put("weight_trials", request.getWeightTrials() != null ? request.getWeightTrials() : 25);
        return ResponseEntity.ok(supervisor.executeCommand(cmd, 8000L));
    }
}
