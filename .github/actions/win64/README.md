# Win64 release candidates

Pushes to `master-x64` only build and test an Actions artifact. The current release series accepts `mb3d-x64-v0.1.1-rc.N`, starting at `rc.1`. Stable tags do not trigger this workflow. The default branch remains `master`.

1. For each new candidate, increment N and move the unreleased changes into a new entry above the previous release in [CHANGELOG-x64.md](../../../CHANGELOG-x64.md). Start with a level-two heading such as `## mb3d-x64-v0.1.1-rc.2 (YYYY-MM-DD)`. Write the release notes below it, then end the entry with a line containing only `---`. Retain the previous entries.
2. Push the changes to `master-x64` and check the Windows build. Tag the tested commit with the approved candidate name. Keep previous tags intact.
3. The tag job checks the branch ancestry and the newest changelog entry. It rebuilds with Lazarus 4.0, checks the formula digests and example inventory, and runs five renders from the extracted ZIP. The one-worker and four-worker ABox renders must match.
4. The release job verifies the checksum and tag target and creates a draft prerelease with the changelog notes, ZIP and SHA-256 file. Verify the assets and notes before publishing as a prerelease. Check for an existing draft before retrying. Keep using candidates until the team has reviewed the results and explicitly decides to enable stable releases.

The release ZIP contains the desktop and command-line executable, formulas, maps, examples, source, licenses, and rebuild and verification instructions. The website's benchmark report and large-scene supplement are maintained separately. This workflow never deploys to the website.

For a local Windows build in a clean checkout, run these commands from the repository root with Lazarus 4.0, Git and Python 3.9 or later on PATH.

```powershell
lazbuild --build-mode=Win64 --cpu=x86_64 --os=win64 --widgetset=win32 Mandelbulb3D.lpi
python .github/actions/win64/package.py
Get-FileHash dist/MB3D-Win64.zip -Algorithm SHA256
```

Compare the digest to `dist/MB3D-Win64.zip.sha256`. The script takes source and resources from Git HEAD. It assumes the executable was freshly built from that exact checkout.
