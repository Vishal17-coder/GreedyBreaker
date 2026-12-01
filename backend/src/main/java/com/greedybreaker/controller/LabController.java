package com.greedybreaker.controller;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.fasterxml.jackson.databind.node.ObjectNode;
import com.greedybreaker.dto.request.ComplexityLabRequest;
import com.greedybreaker.dto.request.RatioHuntRequest;
import com.greedybreaker.exception.EngineExecutionException;
import com.greedybreaker.service.EngineProcessSupervisor;
import jakarta.validation.Valid;
import java.util.LinkedHashMap;
import java.util.Map;
import org.springframework.boot.SpringBootVersion;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;
import org.springframework.web.server.ResponseStatusException;

@RestController
@RequestMapping("/api/v1/labs")
public class LabController {

    private static final long LAB_TIMEOUT_MS = 27_000L;

    private final EngineProcessSupervisor engineSupervisor;
    private final ObjectMapper objectMapper;

    public LabController(EngineProcessSupervisor engineSupervisor, ObjectMapper objectMapper) {
        this.engineSupervisor = engineSupervisor;
        this.objectMapper = objectMapper;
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
        cmd.put("warmup_iterations", request.getWarmupIterations());
        cmd.put("repeats", request.getRepeats());
        cmd.put("seed", request.getSeed());
        cmd.put("timeout_ms", request.getTimeoutMs());

        long supervisorTimeoutMs = Math.max(2_000L, Math.min(LAB_TIMEOUT_MS, request.getTimeoutMs() + 2_500L));
        long startNs = System.nanoTime();
        JsonNode res;
        try {
            res = engineSupervisor.executeCommand(cmd, supervisorTimeoutMs);
        } catch (EngineExecutionException ex) {
            if (ex.getExitCode() == -1) {
                throw new ResponseStatusException(HttpStatus.GATEWAY_TIMEOUT, ex.getMessage(), ex);
            }
            throw ex;
        }
        double roundtripMs = (System.nanoTime() - startNs) / 1_000_000.0;

        if (res instanceof ObjectNode root) {
            ObjectNode backendMeta = objectMapper.createObjectNode();
            backendMeta.put("java_version", System.getProperty("java.version", "unknown"));
            backendMeta.put("jvm_name", System.getProperty("java.vm.name", "unknown"));
            backendMeta.put("jvm_vendor", System.getProperty("java.vendor", "unknown"));
            backendMeta.put("os_name", System.getProperty("os.name", "unknown"));
            backendMeta.put("os_arch", System.getProperty("os.arch", "unknown"));
            backendMeta.put("available_processors", Runtime.getRuntime().availableProcessors());
            String sbVer = SpringBootVersion.getVersion();
            backendMeta.put("spring_boot_version", sbVer != null ? sbVer : "3.3.x");
            backendMeta.put("subprocess_transport", "stdin/stdout JSON IPC");
            backendMeta.put("ipc_roundtrip_ms", Math.round(roundtripMs * 100.0) / 100.0);
            backendMeta.put(
                "jvm_warmup_note",
                "Timed algorithmic kernels execute inside the ahead-of-time compiled C++ subprocess (no JVM JIT/GC inside timed samples); ipc_roundtrip_ms captures backend JVM/process-spawn overhead."
            );

            ObjectNode runtimeEnv = objectMapper.createObjectNode();
            runtimeEnv.set("engine", root.path("environment"));
            runtimeEnv.set("backend", backendMeta);
            root.set("runtime_environment", runtimeEnv);
        }
        return ResponseEntity.ok(res);
    }
}
