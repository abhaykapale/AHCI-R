# Git Upload

Use these PowerShell commands with Git and GitHub CLI (`gh`) installed. Each member signs in to their own GitHub account and uses their own Git author name/email. The owner must grant the teammate repository write access in GitHub Settings → Collaborators. These commands import the supplied modules; they do not recreate earlier development history.

The sequence below creates a new private repository. Change `--private` to `--public` at creation if you want a public repository. Do not pre-create a README, license or `.gitignore` on GitHub. If the repository already has commits, use a fresh working branch from that repository and adapt the integration process rather than replacing its history.

ZIP paths are selected interactively, so commands do not depend on where you downloaded the archives. Both ZIPs have an `AHCI-R/` top-level folder. No code is pushed by downloading or extracting them.

## 1. Member 1 creates the repository and imports the controller

Run from a directory where you want a new `AHCI-R` checkout. Enter `owner/AHCI-R` when prompted, using your actual GitHub owner.

```powershell
gh auth login
gh auth status
git config --global --get user.name
git config --global --get user.email
# If either is missing, set it to your actual name/email before committing.
$Repo = Read-Host 'GitHub repository (owner/AHCI-R)'
$Zip = (Resolve-Path -LiteralPath (Read-Host 'Full path to AHCI-R-Member-1.zip')).Path
New-Item -ItemType Directory -Path AHCI-R -ErrorAction Stop
Set-Location AHCI-R
git init -b main
gh repo create $Repo --private --source . --remote origin
git commit --allow-empty -m "chore: initialize AHCI-R repository"
git push -u origin main
git switch -c integration
git push -u origin integration
git switch -c feature/ahci-controller
$Stage = Join-Path $env:TEMP ('ahci-member1-' + [guid]::NewGuid().ToString('N'))
Expand-Archive -LiteralPath $Zip -DestinationPath $Stage -ErrorAction Stop
Get-ChildItem -LiteralPath (Join-Path $Stage 'AHCI-R') -Force | Copy-Item -Destination . -Recurse -Force
git status --short
git add -- .gitignore README.md CMakeLists.txt docs src/algorithms.cpp src/conformance.cpp include/ahci/algorithms.hpp include/ahci/core.hpp include/ahci/types.hpp tests/test_main.cpp validation/hand-calculated-interval-verification.csv
git diff --cached --stat
git diff --cached --check
git commit -m "feat: import AHCI-R controller, mathematical model and conformance checks"
git push -u origin feature/ahci-controller
gh pr create --base integration --head feature/ahci-controller --title "Import AHCI-R controller and mathematical model" --body "Imports the controller, shared interfaces, build configuration, numerical conformance checks and current implementation documentation. Simulation and evaluation modules arrive in the complementary PR."
```

The controller branch is intentionally incomplete until the teammate's PR is merged. Share the repository address with Member 2 and grant write access before the next step. No build is expected to pass on either partial ZIP alone.

## 2. Member 2 imports simulation and performance evaluation

Run in a separate parent directory on your teammate's machine, after `integration` exists. Use the same repository address.

```powershell
gh auth login
gh auth status
git config --global --get user.name
git config --global --get user.email
$Repo = Read-Host 'GitHub repository (owner/AHCI-R)'
$Zip = (Resolve-Path -LiteralPath (Read-Host 'Full path to AHCI-R-Member-2.zip')).Path
gh repo clone $Repo AHCI-R -- --branch integration
Set-Location AHCI-R
git switch -c feature/simulation-evaluation
$Stage = Join-Path $env:TEMP ('ahci-member2-' + [guid]::NewGuid().ToString('N'))
Expand-Archive -LiteralPath $Zip -DestinationPath $Stage -ErrorAction Stop
Get-ChildItem -LiteralPath (Join-Path $Stage 'AHCI-R') -Force | Copy-Item -Destination . -Recurse -Force
git status --short
git add -- src/baselines.cpp src/simulator.cpp src/traffic.cpp src/metrics.cpp src/event_stream.cpp src/main.cpp include/ahci/simulator.hpp include/ahci/traffic.hpp include/ahci/metrics.hpp include/ahci/event_stream.hpp tests/test_event_stream.py scripts/plot_ahci.py validation/data validation/plots visualizer
git diff --cached --stat
git diff --cached --check
git commit -m "feat: import packet simulation, AQM baselines, telemetry and evaluation interface"
git push -u origin feature/simulation-evaluation
gh pr create --base integration --head feature/simulation-evaluation --title "Import simulation and performance evaluation platform" --body "Imports packet scheduling, traffic scenarios, RED/CoDel/PIE, metric collection, JSONL telemetry, validation assets and the visualization platform. Depends on the complementary controller PR."
```

## 3. Review and merge both imports into integration

Member 2 reviews Member 1's changes, then runs these commands from their checkout:

```powershell
gh pr diff feature/ahci-controller
# After reviewing:
gh pr review feature/ahci-controller --approve
gh pr merge feature/ahci-controller --merge --delete-branch
```

Member 1 reviews Member 2's changes, then runs:

```powershell
gh pr diff feature/simulation-evaluation
# After reviewing:
gh pr review feature/simulation-evaluation --approve
gh pr merge feature/simulation-evaluation --merge --delete-branch
```

Both branches contain disjoint paths, so their combined repository matches `AHCI-R-Final.zip`. Keep the final ZIP as a reference; do not import it again over the two contribution branches.

## 4. Member 1 verifies the combined project

Run after both PRs have merged. Stop and fix any failed check before continuing to the next block. With the Windows Visual Studio generator used below, the binary is in `build/Release`. For a single-configuration generator, use `build/ahci_sim.exe` instead.

```powershell
git fetch --prune origin
git switch integration
git pull --ff-only origin integration
cmake -S . -B build
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
$env:AHCI_SIM_PATH = (Resolve-Path -LiteralPath build/Release/ahci_sim.exe).Path
Set-Location visualizer
npm install
npm run verify
git add -- package-lock.json
git diff --cached --stat
git commit -m "build: lock verified visualizer dependencies"
git push origin integration
Set-Location ..
gh pr create --base main --head integration --title "Integrate AHCI-R controller, simulation and evaluation" --body "Combines both reviewed contribution packages. CTest and npm verify were run on the integrated checkout; the resolved npm dependency lockfile is included."
```

The supplied project had no lockfile, and dependency download access was unavailable during archive preparation. The commands above deliberately generate and verify one on the integrated checkout. If `npm install` or `npm run verify` fails, resolve the failure before creating the final PR; do not claim those checks passed.

## 5. Member 2 reviews final integration and Member 1 merges it

Member 2:

```powershell
git fetch origin
git switch integration
git pull --ff-only origin integration
gh pr diff integration
gh pr review integration --approve
```

Member 1, after review and successful verification:

```powershell
gh pr merge integration --merge
git switch main
git pull --ff-only origin main
```

Each member can then start future work with `git switch -c feature/your-change` from updated `main`. Keep commits tied to work actually performed or reviewed. Local `.env` files stay ignored; commit only `.env.example`.

## Optional single ZIP import

For a single-owner import instead of the split workflow, extract `AHCI-R-Final.zip`, enter its `AHCI-R` folder, and run:

```powershell
gh auth login
$Repo = Read-Host 'New GitHub repository (owner/AHCI-R)'
git init -b main
git add -- .
git diff --cached --stat
git diff --cached --check
git commit -m "feat: import AHCI-R congestion control platform"
gh repo create $Repo --private --source . --remote origin --push
```

Choose one import workflow. The two-member sequence keeps both module imports attributable to the member who imports and reviews them.
