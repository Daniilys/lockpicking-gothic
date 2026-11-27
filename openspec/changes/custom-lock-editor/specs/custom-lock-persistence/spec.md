# Spec Delta

## Purpose

Provides durable storage for custom lock definitions so users can keep their edited locks across application sessions.

## ADDED Requirements

### Requirement: Load custom locks at startup
The system SHALL load custom lock definitions from a JSON file located beside the executable at application startup.

#### Scenario: JSON file exists
- **WHEN** the application starts and a valid custom-lock JSON file exists beside the executable
- **THEN** the custom locks SHALL be available in the lock selection UI

#### Scenario: JSON file is missing
- **WHEN** the application starts and no custom-lock JSON file exists
- **THEN** the application SHALL continue with built-in locks and an empty custom-lock list

#### Scenario: JSON file is invalid
- **WHEN** the application starts and the custom-lock JSON file cannot be parsed or contains invalid lock fields
- **THEN** the application SHALL ignore invalid entries without crashing
- **AND** it SHALL preserve or report the remaining valid built-in and custom content

### Requirement: Save custom locks
The system SHALL persist custom lock definitions to JSON beside the executable after an editor save action.

#### Scenario: Valid custom lock is saved
- **WHEN** a user saves a valid custom lock
- **THEN** its name, plate count, starting positions, and relationship matrix SHALL be written to JSON
- **AND** the lock SHALL remain available after restart

#### Scenario: Save fails
- **WHEN** JSON writing fails
- **THEN** the application SHALL keep the in-memory lock unchanged
- **AND** it SHALL display an error instead of claiming a successful save

### Requirement: Custom lock reload
The system SHALL restore edited custom locks without replacing built-in presets.

#### Scenario: User selects a custom lock
- **WHEN** a custom lock is selected
- **THEN** the lock SHALL initialize with the persisted starting positions and relationships
- **AND** the built-in preset list SHALL remain available
