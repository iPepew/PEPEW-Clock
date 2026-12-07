# Stable OTA — explicit release approval

Development stays on main. Normal commits compile and test; they never publish stable OTA.

Two approved release paths remain available:
- Manual GitHub Actions workflow_dispatch with publish_stable=true.
- One explicit commit on main changing only ota/release-request.json, with schema=1, channel=stable, version matching FW_VERSION, and source_commit equal to its exact single parent (the reviewed candidate).

The request is one-shot: subsequent code changes or unrelated commits cannot reuse it. The workflow checks that the version exceeds the active stable version, builds and tests the exact approved commit, and retains the ota-production environment, signature verification, immutable release checks, and current main-head check. Only GitHub Actions uses the private signing secret; never place it in code or the approval request.

Before approval, inspect CI results and hardware validation status; record any decision to publish without hardware testing. Protect main write access and ota-production as before. If GitHub requires environment approval, the release remains blocked until an authorized reviewer approves it. Never remove that restriction to force a release.

After publication verify the GitHub release, asset and signed ota/stable.json. Release approval does not prove successful device updates.
