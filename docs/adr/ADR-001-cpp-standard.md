
# ADR-001: C++ Language Standard

[English](./ADR-001-cpp-standard.md) |
[简体中文](./ADR-001-cpp-standard_CN.md)

## Status

Proposed

## Context

Nebula is a high-performance distributed communication
and storage system based on C++ and Linux.

The project requires a modern C++ language standard
that supports resource management, concurrent programming,
network infrastructure development, and maintainable
software architecture.

## Alternatives

### C++11 / C++14

Advantages:

- Mature compiler support.
- Basic modern C++ features.
- Broad compatibility.

Disadvantages:

- Limited modern standard library facilities.
- Lack of several useful C++17 features.

### C++17

Advantages:

- Mature compiler and tooling support.
- Modern resource management facilities.
- std::string_view, std::optional, and std::filesystem.
- Structured bindings and improved template facilities.
- Suitable for network and system programming.

Disadvantages:

- No standard language-level coroutines.
- No concepts.
- No std::jthread.

### C++20

Advantages:

- Language-level coroutines.
- Concepts and improved generic programming.
- Additional concurrency facilities.
- Modern standard library improvements.

Disadvantages:

- Additional learning and implementation complexity.
- Coroutine-based networking requires further
  architectural research.

## Decision

Use C++17 as the initial language standard for Nebula,
subject to project approval and toolchain verification.

Evaluate C++20 when specific architectural requirements
justify an upgrade.

## Consequences

Positive:

- Establish a stable modern C++ development baseline.
- Focus on fundamental system programming mechanisms.
- Reduce unnecessary early-stage complexity.

Negative:

- C++20-specific features cannot be used in the
  initial implementation.

## Validation

- Verify compiler support.
- Build a minimal CMake project.
- Compile and execute C++17 feature tests.
- Reevaluate the decision when new requirements arise.

## Related Documents

- [Software Requirements Specification](../requirements/SRS.md)
- [Software Architecture Document](../architecture/SAD.md)
