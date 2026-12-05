# Ubuntu APT repository

Power Guard's Ubuntu packages are distributed through a signed APT repository hosted on GitHub Pages.

## Supported Ubuntu releases

The repository uses one `stable` suite and publishes the architecture-independent Debian package built on Ubuntu 24.04 LTS (Noble). Ubuntu 24.04 LTS is the minimum supported release. Later Ubuntu releases, including interim releases and future LTS releases, use the same package and repository entry.

The package depends on `python3-pyqt6`, which is available from Ubuntu's `universe` component. Ensure that `universe` is enabled on the system. The application package itself is `Architecture: all`; repository indexes are generated for Ubuntu's supported architectures.

The release workflow builds the Debian package on `ubuntu-24.04` so it does not accidentally acquire dependencies newer than the minimum supported Ubuntu release.

## One-time GitHub Pages setup

The APT repository is stored on the `gh-pages` branch of the existing public source repository and deployed using GitHub Actions. No second repository or personal access token is required.

- Source repository: `cahl/power-guard`
- GitHub Pages URL: `https://cahl.github.io/power-guard/`
- Repository data branch: `gh-pages`
- Published content: only the generated APT repository files and landing page; source remains on `main`.

First, make `cahl/power-guard` public. Then open **Settings → Pages** and set **Build and deployment → Source** to **GitHub Actions**. Do not select **Deploy from a branch**: the release workflow explicitly uploads and deploys the repository snapshot after updating `gh-pages`. The `gh-pages` branch remains the durable storage for the signed APT repository, while the Actions deployment publishes its contents.

The first successful tagged release with APT publishing enabled creates and populates `gh-pages`, then deploys it. If the branch already exists, the workflow preserves its existing package pool and metadata when adding later releases.

GitHub Pages is available for public repositories on GitHub Free. The published site and its files are public. Publishing the source repository publicly also makes all source code, issues, pull requests, releases and repository history public; review anything sensitive before changing visibility.

## Create a dedicated APT signing key

Use a dedicated key for this repository, not a personal or source-signing key. The key must remain available for future releases; losing it means clients cannot verify updates without a key rotation.

Generate an unprotected signing key in a temporary GnuPG home. GitHub Actions encrypts repository secrets at rest, and the workflow needs unattended signing:

```bash
export GNUPGHOME="$(mktemp -d)"
chmod 700 "$GNUPGHOME"
gpg --batch --passphrase '' --quick-generate-key \
  "Power Guard APT Repository <cahl@users.noreply.github.com>" rsa4096 sign 0
FINGERPRINT="$(gpg --batch --with-colons --list-secret-keys \
  | awk -F: '$1 == "fpr" { print $10; exit }')"
gpg --armor --export-secret-keys "$FINGERPRINT" > power-guard-apt-signing-key.asc
gpg --armor --export "$FINGERPRINT" > power-guard-apt-public-key.asc
```

Keep a secure offline backup of the secret key. Never commit the secret key to GitHub. The public key is published automatically as `public.key` with the repository.

In **cahl/power-guard**, add this Actions secret under **Settings → Secrets and variables → Actions → Secrets**:

- `APT_SIGNING_KEY`: the complete contents of `power-guard-apt-signing-key.asc`.

Then add this Actions repository variable under **Settings → Secrets and variables → Actions → Variables**:

- `APT_REPOSITORY_ENABLED`: `true`.

The workflow uses the repository's built-in `GITHUB_TOKEN` to update the `gh-pages` branch. No personal access token is needed. The workflow declares `contents: write`, `pages: write`, and `id-token: write`; ensure the repository's Actions settings permit the `GITHUB_TOKEN` to have read and write permissions.

## Client installation

Once the first package has been published and the GitHub Pages deployment has completed, Ubuntu users can install Power Guard with:

```bash
sudo install -d -m 0755 /usr/share/keyrings
curl -fsSL https://cahl.github.io/power-guard/public.key \
  | sudo gpg --dearmor --yes -o /usr/share/keyrings/power-guard-archive-keyring.gpg

sudo tee /etc/apt/sources.list.d/power-guard.sources >/dev/null <<'EOF'
Types: deb
URIs: https://cahl.github.io/power-guard/
Suites: stable
Components: main
Signed-By: /usr/share/keyrings/power-guard-archive-keyring.gpg
EOF

sudo apt update
sudo apt install power-guard
```

The public key is installed into a dedicated keyring and scoped to this repository; it is not added to APT's global trusted keyring.

## Release automation

When a version tag such as `v0.1.4` is pushed:

1. The release workflow validates the Debian, RPM, and Arch package versions.
2. The Debian package is built on Ubuntu 24.04 LTS.
3. The normal GitHub Release is published with all distribution packages.
4. If `APT_REPOSITORY_ENABLED=true`, the workflow imports the dedicated signing key, adds the Debian package to the `stable` repository using `reprepro`, regenerates and signs repository metadata, exports the public key, and pushes the updated repository to the `gh-pages` branch.
5. The same release job uploads that repository snapshot as a Pages artifact and deploys it using GitHub Pages. This explicit deployment is necessary because a push made with the built-in `GITHUB_TOKEN` does not itself start a new Pages deployment workflow.

A separate **Deploy existing APT repository** workflow can be run manually from the Actions tab to deploy the current contents of `gh-pages`, for example after the initial Pages source setting is changed or to recover a deployment.

The APT repository is additive: it does not replace GitHub Releases or the RPM and Arch distribution channels. If APT publishing is not configured, the normal multi-distribution release continues without attempting to publish to the APT repository.

## Updating and removing the repository

APT updates work like any other package source:

```bash
sudo apt update
sudo apt upgrade
```

To remove Power Guard and its APT source:

```bash
sudo apt remove power-guard
sudo rm -f /etc/apt/sources.list.d/power-guard.sources
sudo rm -f /usr/share/keyrings/power-guard-archive-keyring.gpg
sudo apt update
```

Removing the package does not automatically remove user preferences or system configuration files that APT preserves as configuration.
