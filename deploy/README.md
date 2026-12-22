# Deployment

Production runs on [Lightsail](lightsail/README.md). From the development machine, use `bin/deploy.sh VERSION` to deploy a release or `bin/reload.sh` to reload the current release.

The former [Kubernetes deployment](kubernetes/README.md) is retained for recovery and testing. Select it explicitly with `bin/deploy.sh --kubernetes VERSION` or `bin/reload.sh --kubernetes`. Its setup scripts and manifests live in `deploy/kubernetes`.
