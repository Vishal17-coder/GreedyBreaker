package com.greedybreaker.service;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.fasterxml.jackson.databind.node.ObjectNode;
import com.greedybreaker.model.Experiment;
import com.greedybreaker.model.ExperimentConfiguration;
import com.greedybreaker.model.enums.ProblemType;
import org.springframework.stereotype.Service;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;
import java.util.Comparator;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;

/**
 * Computes and verifies deterministic SHA-256 integrity hashes and result digests
 * matching the C++ engine canonical JSON convention.
 */
@Service
public class ReproducibilityService {

    public static final String SCHEMA_VERSION = "2.0";
    public static final String ENGINE_VERSION = "2.0.0";

    private static final Comparator<String> UTF8_KEY_ORDER =
            (a, b) -> Arrays.compareUnsigned(
                    a.getBytes(StandardCharsets.UTF_8),
                    b.getBytes(StandardCharsets.UTF_8)
            );

    private final ObjectMapper objectMapper;
    private final ProblemRegistryService problemRegistryService;

    public ReproducibilityService(ObjectMapper objectMapper, ProblemRegistryService problemRegistryService) {
        this.objectMapper = objectMapper;
        this.problemRegistryService = problemRegistryService;
    }

    public String computeIntegrityHash(Experiment experiment, ExperimentConfiguration cfg) {
        JsonNode bounds = objectMapper.createObjectNode();
        if (cfg.getSearchSpaceJson() != null && !cfg.getSearchSpaceJson().isBlank()) {
            try {
                JsonNode parsed = objectMapper.readTree(cfg.getSearchSpaceJson());
                if (parsed != null && !parsed.isNull()) {
                    bounds = parsed;
                }
            } catch (Exception ignored) {
                bounds = objectMapper.createObjectNode();
            }
        }

        String resolvedStrategy = resolveDefaultStrategyId(experiment.getProblemType(), cfg.getStrategyId());
        String resolvedOracle = resolveDefaultOracleId(experiment.getProblemType(), cfg.getOracleId());

        ObjectNode payload = objectMapper.createObjectNode();
        payload.set("bounds", bounds);
        payload.put("engine_version", ENGINE_VERSION);
        payload.put("limit", cfg.getMaxCandidates());
        payload.put("mode", cfg.getMode().getValue());
        payload.put("oracle_id", resolvedOracle);
        payload.put("problem", experiment.getProblemType().getId());
        payload.put("schema_version", SCHEMA_VERSION);
        payload.put("seed", cfg.getRandomSeed());
        payload.put("strategy", cfg.getStrategy().getValue());
        payload.put("strategy_id", resolvedStrategy);

        return sha256Hex(canonicalJson(payload));
    }

    public String computeResultDigest(
            long instancesEvaluated,
            long counterexampleCount,
            Double worstGap,
            Double averageGap,
            JsonNode minimalInstance) {
        ObjectNode payload = objectMapper.createObjectNode();
        if (averageGap == null || !Double.isFinite(averageGap)) {
            payload.putNull("average_gap");
        } else {
            payload.put("average_gap", averageGap);
        }
        payload.put("counterexample_count", counterexampleCount);
        payload.put("instances_evaluated", instancesEvaluated);
        if (minimalInstance != null && !minimalInstance.isNull()) {
            payload.set("minimal_instance", minimalInstance);
        } else {
            payload.putNull("minimal_instance");
        }
        if (worstGap == null || !Double.isFinite(worstGap)) {
            payload.putNull("worst_gap");
        } else {
            payload.put("worst_gap", worstGap);
        }
        return sha256Hex(canonicalJson(payload));
    }

    public String canonicalJson(JsonNode node) {
        StringBuilder sb = new StringBuilder();
        writeCanonicalJson(node, sb);
        return sb.toString();
    }

    public static String sha256Hex(String input) {
        try {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] digest = md.digest(input.getBytes(StandardCharsets.UTF_8));
            StringBuilder hex = new StringBuilder(digest.length * 2);
            for (byte b : digest) {
                hex.append(Character.forDigit((b >> 4) & 0xF, 16));
                hex.append(Character.forDigit(b & 0xF, 16));
            }
            return hex.toString();
        } catch (NoSuchAlgorithmException e) {
            throw new IllegalStateException("SHA-256 algorithm unavailable in JVM", e);
        }
    }

    public String resolveDefaultStrategyId(ProblemType problemType, String strategyId) {
        if (strategyId != null && !strategyId.isBlank() && !"default".equals(strategyId)) {
            return strategyId;
        }
        return problemRegistryService.findProblemById(problemType.getId())
                .flatMap(p -> p.getStrategies().stream().filter(s -> s.isDefault()).findFirst())
                .map(s -> s.getId())
                .orElse(strategyId != null ? strategyId : "default");
    }

    public String resolveDefaultOracleId(ProblemType problemType, String oracleId) {
        if (oracleId != null && !oracleId.isBlank() && !"default".equals(oracleId)) {
            return oracleId;
        }
        return problemRegistryService.findProblemById(problemType.getId())
                .flatMap(p -> p.getOracles().stream().filter(o -> o.isDefault()).findFirst())
                .map(o -> o.getId())
                .orElse(oracleId != null ? oracleId : "default");
    }

    private void writeCanonicalJson(JsonNode node, StringBuilder out) {
        if (node == null || node.isNull()) {
            out.append("null");
        } else if (node.isBoolean()) {
            out.append(node.asBoolean() ? "true" : "false");
        } else if (node.isIntegralNumber()) {
            out.append(node.bigIntegerValue().toString());
        } else if (node.isNumber()) {
            out.append(formatCanonicalDouble(node.doubleValue()));
        } else if (node.isTextual()) {
            try {
                out.append(objectMapper.writeValueAsString(node.asText()));
            } catch (Exception e) {
                throw new IllegalStateException("Failed to serialize JSON string", e);
            }
        } else if (node.isArray()) {
            out.append('[');
            for (int i = 0; i < node.size(); i++) {
                if (i > 0) out.append(',');
                writeCanonicalJson(node.get(i), out);
            }
            out.append(']');
        } else if (node.isObject()) {
            Map<String, JsonNode> sorted = new TreeMap<>(UTF8_KEY_ORDER);
            node.fields().forEachRemaining(entry -> sorted.put(entry.getKey(), entry.getValue()));
            out.append('{');
            boolean first = true;
            for (Map.Entry<String, JsonNode> entry : sorted.entrySet()) {
                if (!first) out.append(',');
                first = false;
                try {
                    out.append(objectMapper.writeValueAsString(entry.getKey()));
                } catch (Exception e) {
                    throw new IllegalStateException("Failed to serialize JSON key", e);
                }
                out.append(':');
                writeCanonicalJson(entry.getValue(), out);
            }
            out.append('}');
        }
    }

    static String formatCanonicalDouble(double value) {
        if (!Double.isFinite(value)) {
            return "null";
        }
        if (Math.abs(value) < 1e-12) {
            return "0";
        }
        if (Math.abs(value) <= 9007199254740992.0 && Math.floor(value) == value) {
            return Long.toString((long) value);
        }
        double absV = Math.abs(value);
        if (absV >= 1e-5 && absV < 1e9) {
            String s = stripTrailingDecimalZeros(String.format(Locale.ROOT, "%.9f", value));
            return "-0".equals(s) ? "0" : s;
        }
        String expForm = String.format(Locale.ROOT, "%.9e", value);
        int ePos = expForm.indexOf('e');
        if (ePos >= 0) {
            String mant = stripTrailingDecimalZeros(expForm.substring(0, ePos));
            int exp = Integer.parseInt(expForm.substring(ePos + 1));
            return mant + "e" + exp;
        }
        return expForm;
    }

    private static String stripTrailingDecimalZeros(String s) {
        int dot = s.indexOf('.');
        if (dot < 0) return s;
        int end = s.length();
        while (end > dot && s.charAt(end - 1) == '0') {
            end--;
        }
        if (end > dot && s.charAt(end - 1) == '.') {
            end--;
        }
        return s.substring(0, end);
    }
}
