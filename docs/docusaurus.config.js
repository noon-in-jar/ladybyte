const baseUrl = process.env.DOCS_BASE || '/';
const version = process.env.DOCS_VERSION || 'main';

module.exports = {
  title: 'Ladybyte',
  url: process.env.DOCS_URL || 'https://noon-in-jar.github.io',
  baseUrl,
  trailingSlash: true,
  onBrokenLinks: 'throw',
  markdown: {mermaid: true, hooks: {onBrokenMarkdownLinks: 'throw'}},
  themes: ['@docusaurus/theme-mermaid'],
  scripts: [{src: baseUrl + 'search.js', defer: true}],
  presets: [['classic', {
    blog: false,
    pages: false,
    docs: {path: '.generated', routeBasePath: '/', sidebarPath: './sidebars.js'},
    theme: {customCss: './static/site.css'},
  }]],
  themeConfig: {
    colorMode: {respectPrefersColorScheme: true},
    navbar: {
      title: 'Ladybyte',
      items: [
        {type: 'docSidebar', sidebarId: 'manual', label: 'Reference Manual'},
        {type: 'docSidebar', sidebarId: 'cookbook', label: 'Cookbook'},
        {href: 'pathname:///api/', label: 'API Reference', autoAddBaseUrl: true, target: '_self'},
        {type: 'html', position: 'right', value: '<button class="lb-search">Search</button>'},
      ],
    },
    footer: {copyright: 'Ladybyte · ' + version},
    prism: {additionalLanguages: ['cpp', 'cmake']},
  },
};
