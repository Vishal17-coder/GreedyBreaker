package com.greedybreaker.exception;

import com.greedybreaker.dto.response.ErrorResponseDTO;
import com.greedybreaker.dto.response.ValidationResultDTO;
import jakarta.validation.ConstraintViolationException;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.dao.DataIntegrityViolationException;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.http.converter.HttpMessageNotReadableException;
import org.springframework.validation.FieldError;
import org.springframework.web.HttpMediaTypeNotSupportedException;
import org.springframework.web.HttpRequestMethodNotSupportedException;
import org.springframework.web.bind.MethodArgumentNotValidException;
import org.springframework.web.bind.MissingServletRequestParameterException;
import org.springframework.web.bind.annotation.ExceptionHandler;
import org.springframework.web.bind.annotation.RestControllerAdvice;
import org.springframework.web.method.annotation.MethodArgumentTypeMismatchException;
import org.springframework.web.server.ResponseStatusException;

@RestControllerAdvice
public class GlobalExceptionHandler {

    private static final Logger log = LoggerFactory.getLogger(GlobalExceptionHandler.class);

    @ExceptionHandler(ResourceNotFoundException.class)
    public ResponseEntity<ErrorResponseDTO> handleNotFound(ResourceNotFoundException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Resource Not Found", HttpStatus.NOT_FOUND.value(), ex.getMessage());
        return ResponseEntity.status(HttpStatus.NOT_FOUND).body(err);
    }

    @ExceptionHandler(InvalidConfigurationException.class)
    public ResponseEntity<ErrorResponseDTO> handleInvalidConfig(InvalidConfigurationException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Unprocessable Configuration", HttpStatus.UNPROCESSABLE_ENTITY.value(), ex.getMessage());
        if (ex.getErrors() != null) {
            for (ValidationResultDTO.ValidationErrorItem item : ex.getErrors()) {
                err.getErrors().add(item.getField() + ": " + item.getMessage() + " (rejected: " + item.getRejectedValue() + ")");
            }
        }
        return ResponseEntity.status(HttpStatus.UNPROCESSABLE_ENTITY).body(err);
    }

    @ExceptionHandler(MethodArgumentNotValidException.class)
    public ResponseEntity<ErrorResponseDTO> handleValidationErrors(MethodArgumentNotValidException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Validation Failed", HttpStatus.BAD_REQUEST.value(), "Request payload failed schema validation.");
        for (FieldError fe : ex.getBindingResult().getFieldErrors()) {
            err.getErrors().add(fe.getField() + ": " + fe.getDefaultMessage());
        }
        return ResponseEntity.status(HttpStatus.BAD_REQUEST).body(err);
    }

    @ExceptionHandler({
            HttpMessageNotReadableException.class,
            MethodArgumentTypeMismatchException.class,
            MissingServletRequestParameterException.class,
            ConstraintViolationException.class
    })
    public ResponseEntity<ErrorResponseDTO> handleBadRequestSyntax(Exception ex) {
        String message = "Malformed request parameter or JSON payload.";
        if (ex instanceof MethodArgumentTypeMismatchException mismatch && mismatch.getName() != null) {
            message = "Invalid value for parameter '" + mismatch.getName() + "'.";
        } else if (ex instanceof MissingServletRequestParameterException missing) {
            message = "Missing required request parameter '" + missing.getParameterName() + "'.";
        }
        ErrorResponseDTO err = new ErrorResponseDTO("Bad Request", HttpStatus.BAD_REQUEST.value(), message);
        return ResponseEntity.status(HttpStatus.BAD_REQUEST).body(err);
    }

    @ExceptionHandler(IllegalArgumentException.class)
    public ResponseEntity<ErrorResponseDTO> handleIllegalArgument(IllegalArgumentException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Bad Request", HttpStatus.BAD_REQUEST.value(), ex.getMessage());
        return ResponseEntity.status(HttpStatus.BAD_REQUEST).body(err);
    }

    @ExceptionHandler(HttpRequestMethodNotSupportedException.class)
    public ResponseEntity<ErrorResponseDTO> handleMethodNotAllowed(HttpRequestMethodNotSupportedException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Method Not Allowed", HttpStatus.METHOD_NOT_ALLOWED.value(), "HTTP method is not supported for this endpoint.");
        return ResponseEntity.status(HttpStatus.METHOD_NOT_ALLOWED).body(err);
    }

    @ExceptionHandler(HttpMediaTypeNotSupportedException.class)
    public ResponseEntity<ErrorResponseDTO> handleUnsupportedMedia(HttpMediaTypeNotSupportedException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Unsupported Media Type", HttpStatus.UNSUPPORTED_MEDIA_TYPE.value(), "Unsupported Content-Type.");
        return ResponseEntity.status(HttpStatus.UNSUPPORTED_MEDIA_TYPE).body(err);
    }

    @ExceptionHandler(DataIntegrityViolationException.class)
    public ResponseEntity<ErrorResponseDTO> handleDataIntegrity(DataIntegrityViolationException ex) {
        log.warn("Persistence constraint violation: {}", ex.getMostSpecificCause().getMessage());
        ErrorResponseDTO err = new ErrorResponseDTO("Invalid Persistent State", HttpStatus.BAD_REQUEST.value(), "Request violated persistence constraints.");
        return ResponseEntity.status(HttpStatus.BAD_REQUEST).body(err);
    }

    @ExceptionHandler(EngineExecutionException.class)
    public ResponseEntity<ErrorResponseDTO> handleEngineExecution(EngineExecutionException ex) {
        ErrorResponseDTO err = new ErrorResponseDTO("Engine Execution Failure", HttpStatus.INTERNAL_SERVER_ERROR.value(), ex.getMessage());
        if (ex.getStderr() != null && !ex.getStderr().isBlank()) {
            String trimmed = ex.getStderr().trim();
            if (trimmed.length() > 512) {
                trimmed = trimmed.substring(0, 512) + "...";
            }
            err.getErrors().add("Engine stderr: " + trimmed);
        }
        return ResponseEntity.status(HttpStatus.INTERNAL_SERVER_ERROR).body(err);
    }

    @ExceptionHandler(ResponseStatusException.class)
    public ResponseEntity<ErrorResponseDTO> handleResponseStatus(ResponseStatusException ex) {
        HttpStatus status = HttpStatus.resolve(ex.getStatusCode().value());
        String title = status != null ? status.getReasonPhrase() : "Request Error";
        String detail = (ex.getReason() != null && !ex.getReason().isBlank()) ? ex.getReason() : title;
        ErrorResponseDTO err = new ErrorResponseDTO(title, ex.getStatusCode().value(), detail);
        return ResponseEntity.status(ex.getStatusCode()).body(err);
    }

    @ExceptionHandler(Exception.class)
    public ResponseEntity<ErrorResponseDTO> handleGeneric(Exception ex) {
        log.error("Unhandled internal exception", ex);
        ErrorResponseDTO err = new ErrorResponseDTO("Internal Server Error", HttpStatus.INTERNAL_SERVER_ERROR.value(), "An unexpected internal server error occurred.");
        return ResponseEntity.status(HttpStatus.INTERNAL_SERVER_ERROR).body(err);
    }
}
