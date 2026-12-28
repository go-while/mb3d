# Win64 release procedure

The workflow runs on a push to `master-x64` or a tag such as `win64-v1.2.3` or `win64-v1.2.3-rc.1`. The default branch remains `master`. A branch push only builds the Actions artifact. Check the run for the specific commit under the repository's Actions tab.

1. Choose a tested commit on `master-x64` outside the upstream `master` history. Confirm the version and release notes before tagging.
2. Push the approved version tag pointing at that commit. The workflow rebuilds it with Lazarus 4.0 on Windows x64, checks the stock formula digests and example inventory, and runs five renders from the extracted ZIP. The one-worker and four-worker ABox renders must match.
3. For a passing tag, the release job verifies the checksum and tag target before creating an unpublished GitHub draft with the ZIP and SHA-256 file. Inspect the assets, try the desktop checks, document known limitations and mark prereleases appropriately before manually publishing. Check for an existing draft before retrying a failed release job.

The release ZIP contains the desktop and command-line executable, formulas, maps, examples, source, licenses, and rebuild and verification instructions. The website's benchmark report and large-scene supplement are maintained separately. This workflow never deploys to the website.

For a local Windows build in a clean checkout, run these commands from the repository root with Lazarus 4.0, Git and Python 3.9 or later on PATH.

```powershell
lazbuild --build-mode=Win64 --cpu=x86_64 --os=win64 --widgetset=win32 Mandelbulb3D.lpi
python .github/actions/win64/package.py
Get-FileHash dist/MB3D-Win64.zip -Algorithm SHA256
```

Compare the digest to `dist/MB3D-Win64.zip.sha256`. The script takes source and resources from Git HEAD. It assumes the executable was freshly built from that exact checkout.
