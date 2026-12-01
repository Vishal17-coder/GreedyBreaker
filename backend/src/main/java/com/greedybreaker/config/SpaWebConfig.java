package com.greedybreaker.config;

import com.greedybreaker.model.enums.ExperimentStatus;
import com.greedybreaker.model.enums.ProblemType;
import org.springframework.context.annotation.Configuration;
import org.springframework.core.convert.converter.Converter;
import org.springframework.core.io.ClassPathResource;
import org.springframework.core.io.Resource;
import org.springframework.format.FormatterRegistry;
import org.springframework.web.servlet.config.annotation.ResourceHandlerRegistry;
import org.springframework.web.servlet.config.annotation.WebMvcConfigurer;
import org.springframework.web.servlet.resource.PathResourceResolver;

import java.io.IOException;
import java.util.Locale;

/**
 * Serves the bundled React SPA from classpath:/static/, registers query-parameter
 * enum converters (so snake_case ProblemType IDs bind cleanly), and forwards client-side
 * React Router paths to index.html without intercepting /api/** endpoints.
 */
@Configuration
public class SpaWebConfig implements WebMvcConfigurer {

    @Override
    public void addFormatters(FormatterRegistry registry) {
        registry.addConverter(new Converter<String, ProblemType>() {
            @Override
            public ProblemType convert(String source) {
                return ProblemType.fromString(source.trim());
            }
        });
        registry.addConverter(new Converter<String, ExperimentStatus>() {
            @Override
            public ExperimentStatus convert(String source) {
                return ExperimentStatus.valueOf(source.trim().toUpperCase(Locale.ROOT));
            }
        });
    }

    @Override
    public void addResourceHandlers(ResourceHandlerRegistry registry) {
        registry.addResourceHandler("/**")
                .addResourceLocations("classpath:/static/")
                .resourceChain(true)
                .addResolver(new PathResourceResolver() {
                    @Override
                    protected Resource getResource(String resourcePath, Resource location) throws IOException {
                        if (resourcePath.equals("api") || resourcePath.startsWith("api/")) {
                            return null;
                        }
                        if (resourcePath.contains("..") || resourcePath.contains("\\")) {
                            return null;
                        }
                        Resource requested = location.createRelative(resourcePath);
                        if (requested.exists() && requested.isReadable() && checkResource(requested, location)) {
                            return requested;
                        }
                        if (resourcePath.contains(".")) {
                            return null;
                        }
                        Resource index = new ClassPathResource("/static/index.html");
                        return index.exists() ? index : null;
                    }
                });
    }
}
