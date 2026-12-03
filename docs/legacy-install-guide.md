# Legacy standalone installation guide

This document preserves the original Ubuntu-specific installation guide from the repository before the Power Guard application refactor.

It describes the original `ac-disconnect-shutdown.service`, GNOME toggle launcher, and GNOME Executor indicator. It is retained as a reference while the application packaging and cross-desktop interface are developed.

For the original instructions and script, see the initial version of this document in the repository history. The root-level `ac-disconnect-shutdown.sh` is also retained unchanged as the known-working standalone implementation.

> Note: The original README described the generic aggregated AC interface as the default, but the committed script actually has the ThinkPad-specific `USBC000:002` interface active. The standalone script is preserved unchanged; the new application configuration will make this choice explicit and validate it before starting protection.
