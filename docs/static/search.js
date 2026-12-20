(() => {
  const root = new URL('.', document.currentScript.src);
  let index;
  document.addEventListener('click', async event => {
    if (!event.target.closest('.lb-search')) return;
    const dialog = document.createElement('dialog');
    dialog.className = 'lb-results';
    dialog.innerHTML = '<form method="dialog"><input type="search" aria-label="Search documentation" placeholder="Page or C++ symbol" autofocus><button>Close</button></form><div>Loading…</div>';
    document.body.append(dialog);
    dialog.onclose = () => dialog.remove();
    dialog.showModal();
    const results = dialog.lastElementChild;
    const input = dialog.querySelector('input');
    try {
      index ??= await (await fetch(new URL('api/search.json', root))).json();
    } catch {
      results.textContent = 'Search index unavailable.';
      return;
    }
    input.oninput = () => {
      const query = input.value.toLowerCase().trim();
      results.replaceChildren();
      const matches = index.filter(([label]) => label.toLowerCase().includes(query));
      const exact = ([label]) => label.toLowerCase().split(/::| · /).pop() === query;
      matches.sort((a, b) => exact(b) - exact(a));
      for (const [label, path] of matches) {
        const link = document.createElement('a');
        link.href = new URL(path, root);
        link.textContent = label;
        results.append(link);
      }
      if (!results.childElementCount) results.textContent = 'No matches';
    };
    input.oninput();
  });
})();
