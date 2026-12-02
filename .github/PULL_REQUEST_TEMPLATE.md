## Summary

<!-- Concise description of the change and why it is needed. -->

## Feature Spec Gate

- **Linked Spec Path**: `docs/specs/<feature>.md` *(or `N/A — chore/docs without feature spec`)*
- **Final Spec Status**: `APPROVED`

## Verification Checklist

- [ ] **Commands Run**:
  - [ ] `make build`
  - [ ] `make test` (`ctest --output-on-failure`)
  - [ ] `make format` (`clang-format --dry-run --Werror`)
  - [ ] `./scripts/check_spec_gate.sh` *(if a feature spec is present)*
- [ ] **Tests Added / Updated**: `tests/<subsystem>_test.cpp` *(or explain why N/A)*
- [ ] **ADRs & Living Wiki Updated**: `docs/adr/` and `docs/subsystems/` synced *(or N/A)*
- [ ] **Public Header Check**: `include/engine/` remains free of GLFW, OpenGL/GLAD, and ImGui leakage

## Rollback Notes

<!-- How to safely revert this PR if issues arise (e.g., `git revert <merge-sha>`, no schema/save-format migration). -->
