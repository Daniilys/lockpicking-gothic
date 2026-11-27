# Spec Delta

## Purpose

Lets users construct and edit custom lock configurations in the raylib application and immediately determine whether the configuration is solvable.

## ADDED Requirements

### Requirement: Custom lock configuration
The system SHALL allow users to edit a custom lock's plate count, each plate's starting position, and the relationship from one plate to another.

#### Scenario: Plate count is changed
- **WHEN** a user changes the plate count
- **THEN** the lock SHALL contain only the selected number of plates
- **AND** every plate SHALL receive a valid starting position and an identity diagonal relationship

#### Scenario: Starting position is changed
- **WHEN** a user changes a plate's starting position
- **THEN** the plate SHALL use the selected value within the existing slot range
- **AND** the lock SHALL be validated immediately

#### Scenario: Relationship is changed
- **WHEN** a user changes a relationship between two plates
- **THEN** the relationship SHALL be set to none, with, or against
- **AND** the lock SHALL be validated immediately

### Requirement: Randomize starting positions
The system SHALL provide a randomization action that assigns valid starting positions to the lock's plates.

#### Scenario: Randomize is activated
- **WHEN** a user activates randomize
- **THEN** every plate SHALL receive a randomly selected position from minus three through plus three
- **AND** the lock SHALL be validated immediately

### Requirement: Live solvability feedback
The system SHALL validate a custom lock after each configuration change and expose its result in the editor.

#### Scenario: Configuration is solvable
- **WHEN** validation finds at least one sequence reaching all-zero positions without wall collisions
- **THEN** the editor SHALL show a success label

#### Scenario: Configuration is unsolvable
- **WHEN** validation cannot find a sequence reaching all-zero positions without wall collisions
- **THEN** the editor SHALL show a red unsolvable label

#### Scenario: Configuration is solved by an already-zero starting state
- **WHEN** every starting position is zero
- **THEN** validation SHALL consider the lock solvable
