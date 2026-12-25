import { defineConfig } from "vitepress";

const repository = "https://github.com/puffball1567/raylib-km";
const base = "/raylib-km/";

const sidebar = [
  {
    text: "Introduction",
    items: [
      { text: "Overview", link: "/" },
      { text: "Installation", link: "/installation" },
      { text: "Getting started", link: "/getting-started" },
      { text: "Tutorial: Coin catcher", link: "/tutorial" },
    ],
  },
  {
    text: "Demos",
    items: [
      { text: "All demos", link: "/demos/" },
      { text: "Pong", link: "/demos/pong" },
      { text: "Coin catcher", link: "/tutorial" },
      { text: "Snake", link: "/demos/snake" },
      { text: "Brick breaker", link: "/demos/brick-breaker" },
      { text: "Platformer", link: "/demos/platformer" },
      { text: "Space rocks", link: "/demos/space-rocks" },
      { text: "Mine finder", link: "/demos/mine-finder" },
      { text: "3D maze", link: "/demos/maze3d" },
      { text: "Farm", link: "/demos/farm" },
      { text: "RPG", link: "/demos/rpg" },
      { text: "Quiz", link: "/demos/quiz" },
    ],
  },
  {
    text: "Platforms",
    items: [
      { text: "Linux", link: "/platforms/linux" },
      { text: "macOS", link: "/platforms/macos" },
      { text: "Windows", link: "/platforms/windows" },
      { text: "Web", link: "/web" },
      { text: "Publishing a game", link: "/publishing" },
    ],
  },
  {
    text: "Guide",
    items: [{ text: "Using raylib from Kinmokusei", link: "/guide" }],
  },
  {
    text: "Reference",
    items: [
      {
        text: "API reference",
        link: "/api/",
        collapsed: true,
        items: [
          { text: "Core", link: "/api/core" },
          { text: "Shapes", link: "/api/shapes" },
          { text: "Images and textures", link: "/api/textures" },
          { text: "Fonts and text", link: "/api/text" },
          { text: "3D models and meshes", link: "/api/models" },
          { text: "Audio", link: "/api/audio" },
          { text: "raymath", link: "/api/raymath" },
          { text: "rcamera", link: "/api/rcamera" },
          { text: "rlgl", link: "/api/rlgl" },
          { text: "raylib-km additions", link: "/api/additions" },
          { text: "Types and constants", link: "/api/types" },
        ],
      },
      { text: "Known raylib 6.2 issues", link: "/known-issues" },
      { text: "Coverage", link: "/coverage" },
    ],
  },
];

export default defineConfig({
  lang: "en-US",
  title: "raylib-km",
  titleTemplate: ":title · raylib-km",
  description: "raylib 6.2 bindings for the Kinmokusei programming language.",
  base,
  cleanUrls: true,
  lastUpdated: true,
  srcExclude: ["README.md"],
  head: [["link", { rel: "icon", type: "image/svg+xml", href: `${base}favicon.svg` }]],
  themeConfig: {
    logo: { src: "/favicon.svg", alt: "" },
    nav: [
      { text: "Getting started", link: "/getting-started" },
      { text: "Tutorial", link: "/tutorial" },
      { text: "Demos", link: "/demos/" },
      { text: "Guide", link: "/guide" },
      { text: "API", link: "/api/" },
      {
        text: "v0.4.1",
        items: [
          { text: "Release notes", link: `${repository}/releases` },
          { text: "Kinmokusei", link: "https://puffball1567.github.io/kinmokusei/" },
          { text: "raylib", link: "https://www.raylib.com/" },
        ],
      },
    ],
    socialLinks: [{ icon: "github", link: repository }],
    sidebar,
    outline: { level: 2, label: "On this page" },
    search: { provider: "local" },
    editLink: {
      pattern: `${repository}/edit/devel/docs/:path`,
      text: "Edit this page on GitHub",
    },
    lastUpdated: { text: "Last updated", formatOptions: { dateStyle: "medium" } },
    footer: {
      message: "raylib-km is released under the zlib/libpng license, the same as raylib.",
      copyright: "Copyright © 2026 puffball1567",
    },
  },
});
