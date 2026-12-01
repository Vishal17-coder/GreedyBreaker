package com.greedybreaker.service;

import com.fasterxml.jackson.annotation.JsonIgnoreProperties;
import com.fasterxml.jackson.core.type.TypeReference;
import com.fasterxml.jackson.databind.ObjectMapper;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Service;

/**
 * Loads preset currency denomination datasets from {@code data/currencies.json}.
 * Every record preserves {@code source}, {@code needs_verification}, and optional
 * verification provenance metadata.
 */
@Service
public class CurrencyCatalogService {

    private static final Logger log = LoggerFactory.getLogger(CurrencyCatalogService.class);

    @JsonIgnoreProperties(ignoreUnknown = true)
    public record CurrencyEntry(
        String code,
        String name,
        String category,
        String minor_unit,
        List<Long> denominations,
        String source,
        String source_name,
        String reference_url,
        String verification_date,
        String exclusions,
        boolean needs_verification
    ) {
        public CurrencyEntry(
            String code,
            String name,
            String category,
            String minor_unit,
            List<Long> denominations,
            String source,
            boolean needs_verification
        ) {
            this(code, name, category, minor_unit, denominations, source, null, null, null, null, needs_verification);
        }
    }

    private final ObjectMapper objectMapper;
    private final String configuredPath;

    public CurrencyCatalogService(
        ObjectMapper objectMapper,
        @Value("${greedybreaker.data.currencies-path:}") String configuredPath
    ) {
        this.objectMapper = objectMapper;
        this.configuredPath = configuredPath;
    }

    public List<CurrencyEntry> getCurrencies() {
        Path path = resolveCatalogPath();
        try {
            List<CurrencyEntry> entries = objectMapper.readValue(
                Files.readAllBytes(path),
                new TypeReference<List<CurrencyEntry>>() {}
            );
            return entries;
        } catch (IOException e) {
            log.error("Failed to load currency catalog from {}", path, e);
            throw new IllegalStateException("Failed to load currency reference catalog.");
        }
    }

    private Path resolveCatalogPath() {
        if (configuredPath != null && !configuredPath.isBlank()) {
            Path p = Path.of(configuredPath).toAbsolutePath().normalize();
            if (Files.isRegularFile(p)) {
                return p;
            }
            log.error("Configured currency dataset path does not exist or is not a file: {}", p);
            throw new IllegalStateException("Configured currency reference catalog could not be loaded.");
        }
        List<Path> candidates = List.of(
            Path.of("data/currencies.json"),
            Path.of("../data/currencies.json"),
            Path.of("/app/reference-data/currencies.json"),
            Path.of("/workspace/data/currencies.json")
        );
        for (Path candidate : candidates) {
            if (Files.isRegularFile(candidate)) {
                return candidate;
            }
        }
        throw new IllegalStateException("Currency dataset not found in reference locations.");
    }
}
