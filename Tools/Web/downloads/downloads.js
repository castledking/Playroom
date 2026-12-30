"use strict";

// Promote a new release only when all four packages are uploaded. Pinned
// links below the banner still work during publication or API throttling.
const repo = "castledking/Playroom";
fetch("https://api.github.com/repos/" + repo + "/releases/latest")
    .then(response => {
        if (!response.ok) throw new Error("Release lookup failed");
        return response.json();
    })
    .then(release => {
        if (release.draft || release.prerelease || !release.tag_name) return;
        const tag = encodeURIComponent(release.tag_name);
        const root = "https://github.com/" + repo + "/releases/";
        const links = [...document.querySelectorAll("[data-asset]")];
        const assets = links.map(link => release.assets.find(asset =>
            asset.name === link.dataset.asset && asset.state === "uploaded" && asset.size > 0 &&
            asset.browser_download_url === root + "download/" + tag + "/" + asset.name));
        if (!assets.every(Boolean)) return;
        const version = document.querySelector("#version");
        version.textContent = release.tag_name;
        version.parentElement.href = root + "tag/" + tag;
        links.forEach((link, i) => {
            const size = assets[i].size / 1048576;
            link.href = assets[i].browser_download_url;
            link.querySelector("span").textContent = size.toFixed(size < 10 ? 1 : 0) + " MiB";
        });
    })
    .catch(() => { /* Keep the verified static downloads. */ });
