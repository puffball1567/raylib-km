<script setup lang="ts">
// Shows every demo as a card with its animation. Each card links to the page
// that lets the reader play the demo and explains how it is made.
import { withBase } from "vitepress";

interface Demo {
  title: string;
  kind: string;
  summary: string;
  link: string;
  image: string;
}

const demos: Demo[] = [
  {
    title: "Pong",
    kind: "Arcade",
    summary: "Paddles and a ball, a computer player, rules kept apart from drawing",
    link: "/demos/pong",
    image: "/images/pong.gif",
  },
  {
    title: "Coin catcher",
    kind: "Arcade",
    summary: "Built step by step in the tutorial",
    link: "/tutorial",
    image: "/images/coin-catcher.gif",
  },
  {
    title: "Snake",
    kind: "Arcade",
    summary: "A grid, moving at a fixed interval, enums",
    link: "/demos/snake",
    image: "/images/snake.gif",
  },
  {
    title: "Brick breaker",
    kind: "Ball and paddle",
    summary: "Bouncing, aiming with the paddle, a wall of bricks, raymath",
    link: "/demos/brick-breaker",
    image: "/images/brick-breaker.gif",
  },
  {
    title: "Platformer",
    kind: "Action",
    summary: "A tile map, gravity and jumping, tile collisions, a scrolling 2D camera",
    link: "/demos/platformer",
    image: "/images/platformer.gif",
  },
  {
    title: "Space rocks",
    kind: "Shooter",
    summary: "Angles and vectors, drifting, screen wrapping, splitting rocks",
    link: "/demos/space-rocks",
    image: "/images/space-rocks.gif",
  },
  {
    title: "Mine finder",
    kind: "Puzzle",
    summary: "The mouse, left and right clicks, recursion",
    link: "/demos/mine-finder",
    image: "/images/mine-finder.gif",
  },
  {
    title: "3D maze",
    kind: "3D",
    summary: "A first-person camera, cubes, grid collisions, a map over the 3D scene",
    link: "/demos/maze3d",
    image: "/images/maze3d.gif",
  },
  {
    title: "Farm",
    kind: "RPG",
    summary: "A tile sheet, an inventory, saving, a minimap, two players on a split screen",
    link: "/demos/farm",
    image: "/images/farm.gif",
  },
  {
    title: "RPG",
    kind: "RPG",
    summary: "Turn-based battles, menus in steps, messages, levels, saving in slots",
    link: "/demos/rpg",
    image: "/images/rpg.gif",
  },
  {
    title: "Quiz",
    kind: "Quiz",
    summary: "Questions from a text file, shuffling, a time limit, mouse and keys, a saved best score",
    link: "/demos/quiz",
    image: "/images/quiz.gif",
  },
];
</script>

<template>
  <ul class="demo-gallery">
    <li v-for="demo in demos" :key="demo.link">
      <a class="demo-card" :href="withBase(demo.link)">
        <img :src="withBase(demo.image)" :alt="demo.title" loading="lazy" />
        <span class="demo-text">
          <span class="demo-heading">
            <span class="demo-title">{{ demo.title }}</span>
            <span class="demo-kind">{{ demo.kind }}</span>
          </span>
          <span class="demo-summary">{{ demo.summary }}</span>
        </span>
      </a>
    </li>
  </ul>
</template>

<style scoped>
.demo-gallery {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(240px, 1fr));
  gap: 16px;
  margin: 24px 0;
  padding: 0;
  list-style: none;
}

.demo-gallery li {
  margin: 0;
}

.demo-card {
  display: flex;
  flex-direction: column;
  height: 100%;
  overflow: hidden;
  border: 1px solid var(--vp-c-divider);
  border-radius: 8px;
  color: inherit;
  text-decoration: none;
  background: var(--vp-c-bg-soft);
  transition: border-color 0.2s, transform 0.2s;
}

.demo-card:hover,
.demo-card:focus-visible {
  border-color: var(--vp-c-brand-1);
  transform: translateY(-2px);
}

.demo-card img {
  display: block;
  width: 100%;
  aspect-ratio: 16 / 9;
  object-fit: contain;
  background: #000;
}

.demo-text {
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 12px 14px 14px;
}

.demo-heading {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 8px;
}

.demo-title {
  font-weight: 600;
  color: var(--vp-c-text-1);
}

.demo-kind {
  flex-shrink: 0;
  font-size: 12px;
  color: var(--vp-c-text-2);
}

.demo-summary {
  font-size: 14px;
  line-height: 1.5;
  color: var(--vp-c-text-2);
}
</style>
