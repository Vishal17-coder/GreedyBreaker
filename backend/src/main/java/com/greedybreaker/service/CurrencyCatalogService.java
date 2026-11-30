package com.greedybreaker.service;

import com.fasterxml.jackson.core.type.TypeReference;
import com.fasterxml.jackson.databind.ObjectMapper;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Service;

/**
 * Loads preset currency denomination datasets from {@code data/currencies.json}.
 * Every record preserves {@code source} and {@code needs_verification} metadata.
 */
@Service
public class CurrencyCatalogService {

    public record CurrencyEntry(
        String code,
        String name,
        String category,
        String minor_unit,
        List<Long> denominations,
        String source,
        boolean needs_verification
    ) {}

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
            throw new IllegalStateException("Failed to load currency catalog from " + path, e);
        }
    }

    private Path resolveCatalogPath() {
        if (configuredPath != null && !configuredPath.isBlank()) {
            Path p = Path.of(configuredPath);
            if (Files.isRegularFile(p)) {
                return p;
            }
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
        throw new IllegalStateException("Currency dataset not found in data/currencies.json or /app/reference-data/currencies.json");
    }
}
