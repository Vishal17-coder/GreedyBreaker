package com.greedybreaker.controller;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.fasterxml.jackson.databind.node.ArrayNode;
import com.fasterxml.jackson.databind.node.ObjectNode;
import com.greedybreaker.dto.request.AtmAuditRequest;
import com.greedybreaker.dto.request.CurrencyRepairRequest;
import com.greedybreaker.service.CurrencyCatalogService;
import com.greedybreaker.service.EngineProcessSupervisor;
import jakarta.validation.Valid;
import java.util.LinkedHashMap;
import java.util.Map;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;
import org.springframework.web.server.ResponseStatusException;

@RestController
@RequestMapping("/api/v1")
public class AtmAndCurrencyController {

    private static final long ENGINE_COMMAND_TIMEOUT_MS = 20_000L;

    private final CurrencyCatalogService catalogService;
    private final EngineProcessSupervisor engineSupervisor;
    private final ObjectMapper objectMapper;

    public AtmAndCurrencyController(
        CurrencyCatalogService catalogService,
        EngineProcessSupervisor engineSupervisor,
        ObjectMapper objectMapper
    ) {
        this.catalogService = catalogService;
        this.engineSupervisor = engineSupervisor;
        this.objectMapper = objectMapper;
    }

    @GetMapping("/currencies/audit")
    public ResponseEntity<JsonNode> auditCurrencies() {
        var entries = catalogService.getCurrencies();
        ArrayNode audited = objectMapper.createArrayNode();

        long unverifiedCount = 0;
        for (var entry : entries) {
            if (entry.needs_verification()) {
                unverifiedCount++;
            }
            Map<String, Object> cmd = new LinkedHashMap<>();
            cmd.put("schema_version", "2.0");
            cmd.put("command", "coin_audit");
            cmd.put("denominations", entry.denominations());

            JsonNode engineResult = engineSupervisor.executeCommand(cmd, ENGINE_COMMAND_TIMEOUT_MS);
            ObjectNode merged = objectMapper.createObjectNode();
            merged.put("code", entry.code());
            merged.put("name", entry.name());
            merged.put("category", entry.category());
            merged.put("minor_unit", entry.minor_unit());
            merged.put("source", entry.source());
            if (entry.source_name() != null) {
                merged.put("source_name", entry.source_name());
            }
            if (entry.reference_url() != null) {
                merged.put("reference_url", entry.reference_url());
            }
            if (entry.verification_date() != null) {
                merged.put("verification_date", entry.verification_date());
            }
            if (entry.exclusions() != null) {
                merged.put("exclusions", entry.exclusions());
            }
            merged.put("needs_verification", entry.needs_verification());
            if (engineResult.isObject()) {
                ObjectNode engObj = (ObjectNode) engineResult;
                engObj.fields().forEachRemaining(kv -> merged.set(kv.getKey(), kv.getValue()));
            }
            audited.add(merged);
        }

        ObjectNode response = objectMapper.createObjectNode();
        response.put("schema_version", "2.0");
        response.put("audited_count", entries.size());
        response.put(
            "verification_notice",
            unverifiedCount == 0
                ? "All reference denomination records are verified against central-bank, mint, and archival/literature references (see per-entry verification_date and exclusions)."
                : unverifiedCount + " of " + entries.size() + " reference denomination tables still carry needs_verification=true pending authoritative check."
        );
        response.set("currencies", audited);
        return ResponseEntity.ok(response);
    }

    @PostMapping("/currencies/repair")
    public ResponseEntity<JsonNode> repairCurrency(@Valid @RequestBody CurrencyRepairRequest request) {
        Map<String, Object> cmd = new LinkedHashMap<>();
        cmd.put("schema_version", "2.0");
        cmd.put("command", "repair_coin");
        cmd.put("denominations", request.getDenominations());

        JsonNode result = engineSupervisor.executeCommand(cmd, ENGINE_COMMAND_TIMEOUT_MS);
        return ResponseEntity.ok(result);
    }

    @PostMapping("/atm/audit")
    public ResponseEntity<JsonNode> auditAtm(@Valid @RequestBody AtmAuditRequest request) {
        if (request.getDenominations().size() != request.getCounts().size()) {
            throw new ResponseStatusException(
                HttpStatus.BAD_REQUEST,
                "denominations and counts must have the same number of entries"
            );
        }
        if (request.getMaxAmount() < request.getMinAmount()) {
            throw new ResponseStatusException(
                HttpStatus.BAD_REQUEST,
                "maxAmount must be >= minAmount"
            );
        }
        long gridCount = ((request.getMaxAmount() - request.getMinAmount()) / request.getStep()) + 1;
        if (gridCount > 250) {
            throw new ResponseStatusException(
                HttpStatus.BAD_REQUEST,
                "Amount grid cannot exceed 250 points"
            );
        }

        Map<String, Object> cmd = new LinkedHashMap<>();
        cmd.put("schema_version", "2.0");
        cmd.put("command", "atm_audit");
        cmd.put("denominations", request.getDenominations());
        cmd.put("counts", request.getCounts());
        cmd.put("min_amount", request.getMinAmount());
        cmd.put("max_amount", request.getMaxAmount());
        cmd.put("step", request.getStep());
        cmd.put("seed", request.getSeed());
        cmd.put("mc_trials", request.getMcTrials());

        JsonNode result = engineSupervisor.executeCommand(cmd, ENGINE_COMMAND_TIMEOUT_MS);
        return ResponseEntity.ok(result);
    }
}
