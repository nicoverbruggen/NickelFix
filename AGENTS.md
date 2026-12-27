# NickelFix documentation

Keep the README useful for choosing a package, installing it and understanding each fix. Link the installation instructions to the minimum supported versions in `doc/compatibility.md`. Distinguish package requirements from the requirements of individual fixes. Keep the overview graphic and its editable source consistent. Do not document `NickelHintFix` or `NickelJustifyFix` in user-facing docs; neither had a public release.

Run the package on the stated firmware in a virtual environment or on a device before claiming compatibility. Reproduce the problem and exercise the fix before claiming it works. A successful build, matching symbols or a startup log alone cannot establish that. Never infer a hardware test from a virtual run.

Keep firmware minimums, fix coverage by hardware and firmware line, and exact reference builds in `doc/compatibility.md`. Link to it from the engineering and validation guides. Describe the affected code paths in `doc/kobo-engineering.md`. Recheck the relevant behavior on each new firmware release. Extend a range only when the evidence covers it. List individual versions when there are gaps.

Keep repeatable procedures and expected behavior in `doc/validation.md`. Keep test dates, tester names, device inventories, measurements and pass/fail reports in local, untracked development notes. Preserve technical details that explain the problem or the fix, including firmware constants.
