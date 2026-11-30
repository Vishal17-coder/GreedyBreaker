package com.greedybreaker.chat;

import com.greedybreaker.dto.request.ChatMessageDTO;
import java.util.List;
import org.springframework.stereotype.Component;

/**
 * Test-only offline mock ExplanationProvider. Resides strictly under src/test/java
 * so it is never packaged into production builds.
 */
@Component
public class MockProvider implements ExplanationProvider {

    private boolean simulateFailure = false;
    private String lastSystemPrompt;
    private String lastDataBlock;
    private List<ChatMessageDTO> lastMessages;
    private String customReply;

    @Override
    public String id() {
        return "mock";
    }

    @Override
    public boolean isConfigured() {
        return true;
    }

    public void reset() {
        this.simulateFailure = false;
        this.lastSystemPrompt = null;
        this.lastDataBlock = null;
        this.lastMessages = null;
        this.customReply = null;
    }

    public void setSimulateFailure(boolean simulateFailure) {
        this.simulateFailure = simulateFailure;
    }

    public void setCustomReply(String customReply) {
        this.customReply = customReply;
    }

    public String getLastSystemPrompt() {
        return lastSystemPrompt;
    }

    public String getLastDataBlock() {
        return lastDataBlock;
    }

    public List<ChatMessageDTO> getLastMessages() {
        return lastMessages;
    }

    @Override
    public ProviderResult explain(
            GroundedExperimentContext ctx,
            String fixedSystemPrompt,
            String delimitedDataBlock,
            List<ChatMessageDTO> messages) {
        this.lastSystemPrompt = fixedSystemPrompt;
        this.lastDataBlock = delimitedDataBlock;
        this.lastMessages = messages;
        if (simulateFailure) {
            throw new IllegalStateException("Simulated mock LLM provider timeout/failure");
        }
        if (customReply != null) {
            return new ProviderResult(customReply, "LLM");
        }
        String reply = String.format(
                "Mock LLM summary for %s (%s): status=%s, strategy=%s, oracle=%s, evaluated=%d.",
                ctx.experimentId(), ctx.problemType(), ctx.status(),
                ctx.strategyId(), ctx.oracleId(), ctx.instancesEvaluated());
        return new ProviderResult(reply, "LLM");
    }
}
