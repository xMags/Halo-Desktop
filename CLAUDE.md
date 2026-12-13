# Halo Ember: agent notes

Halo Ember is the experimental Windows app for Halo (it was called Halo Desktop up to
1.1.0). The project guide is `README.md`; build, installer and test-server steps are there.
User guides live on the Last Projects site (`/docs/halo/halo-ember`), not in the README.

## Releases

Every release also updates the product site, https://halo.lastprojects.com, which lives
in the private repository `xMags/Product-Sites` (folder `halo/`). Its "Download Halo
Ember" button links this repository's installers by name, and the names carry the
version (`HaloEmber-X.Y.Z-Setup.exe`, `HaloEmber-X.Y.Z-ARM64-Setup.exe`; 1.1.0 and
earlier were `HaloDesktop-...`), so once the GitHub release is published, update the
button's two links there. The steps are under "After a product release" in that
repository's README. Pushing it deploys, so ask first.
