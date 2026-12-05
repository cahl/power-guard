# Ubuntu APT repository

Power Guard's Ubuntu packages are distributed through a signed APT repository hosted on GitHub Pages.

## Supported Ubuntu releases

The repository uses one `stable` suite and publishes the architecture-independent Debian package built on Ubuntu 24.04 LTS (Noble). Ubuntu 24.04 LTS is the minimum supported release. Later Ubuntu releases, including interim releases and future LTS releases, use the same package and repository entry.

The package depends on `python3-pyqt6`, which is available from Ubuntu's `universe` component. Ensure that `universe` is enabled on the system. The application package itself is `Architecture: all`; repository indexes are generated for Ubuntu's supported architectures.

The release workflow builds the Debian package on `ubuntu-24.04` so it does not accidentally acquire dependencies newer than the minimum supported Ubuntu release.

## One-time repository setup

The public repository is a separate repository so the private source repository can remain private:

- Repository: `cahl/power-guard-apt`
- GitHub Pages URL: `https://cahl.github.io/power-guard-apt/`
- Published branch: `gh-pages`

Create an **empty public GitHub repository** named `power-guard-apt` under the `cahl` account. Do not add a README, license, or .gitignore; the release workflow initializes the `gh-pages` branch on its first publication.

In the new repository, open **Settings → Pages** and configure **Deploy from a branch**, selecting `gh-pages` and the root folder. GitHub Pages is available for public repositories on GitHub Free. The published site and its files are public.

### Create a dedicated APT signing key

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

Keep a secure offline backup of the secret key. Never commit the secret key to either GitHub repository.

In the **private `cahl/power-guard` source repository**, add these Actions secrets under **Settings → Secrets and variables → Actions → Secrets**:

- `APT_SIGNING_KEY`: the complete contents of `power-guard-apt-signing-key.asc`.
- `APT_REPOSITORY_TOKEN`: a fine-grained personal access token with access limited to the public `cahl/power-guard-apt` repository and **Contents: Read and write** permission.

Then add this Actions repository variable under **Settings → Secrets and variables → Actions → Variables**:

- `APT_REPOSITORY_ENABLED`: `true`.

The token is only used to push the generated repository to the separate public repository. It is not embedded in published files. The workflow uses a dedicated signing key to sign the APT Release metadata.

## Client installation

Once the first package has been published and GitHub Pages has finished deploying, Ubuntu users can install Power Guard with:

```bash
sudo install -d -m 0755 /usr/share/keyrings
curl -fsSL https://cahl.github.io/power-guard-apt/public.key \
  | sudo gpg --dearmor --yes -o /usr/share/keyrings/power-guard-archive-keyring.gpg

sudo tee /etc/apt/sources.list.d/power-guard.sources >/dev/null <<'EOF'
Types: deb
URIs: https://cahl.github.io/power-guard-apt/
Suites: stable
Components: main
Signed-By: /usr/share/keyrings/power-guard-archive-keyring.gpg
EOF

sudo apt update
sudo apt install power-guard
```

The public key is installed into a dedicated keyring and scoped to this repository; it is not added to APT's global trusted keyring.

## Release automation

When a version tag such as `v0.1.2` is pushed:

1. The existing release workflow validates the Debian, RPM, and Arch package versions.
2. The Debian package is built on Ubuntu 24.04 LTS.
3. The normal GitHub Release is published with all distribution packages.
4. If `APT_REPOSITORY_ENABLED=true`, the workflow imports the dedicated signing key, adds the Debian package to the `stable` repository using `reprepro`, regenerates and signs repository metadata, exports the public key, and pushes the updated repository to the `gh-pages` branch.
5. GitHub Pages publishes the updated static repository.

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
