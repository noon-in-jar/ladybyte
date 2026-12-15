(() => {
  const links = JSON.parse(document.getElementById("ladybook-legacy-api").textContent);
  const redirect = () => {
    let fragment;
    try {
      fragment = decodeURIComponent(window.location.hash.slice(1));
    } catch (error) {
      return;
    }
    if (!fragment || document.getElementById(fragment)) return;

    const canonical = fragment.replace(/^_CPPv[23]/, "_CPPv4");
    if (Object.hasOwn(links, canonical)) window.location.replace(links[canonical]);
  };

  redirect();
  window.addEventListener("hashchange", redirect);
})();
