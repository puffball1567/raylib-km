<script setup lang="ts">
// Shows a demo's animation with a Play button. Clicking it replaces the
// animation with the demo's page in an iframe, so the demo's WebAssembly is
// downloaded and run only when the reader asks for it.
import { ref } from "vue";
import { withBase } from "vitepress";

const props = defineProps<{ name: string; title: string; poster: string }>();
const playing = ref(false);
const frame = ref<HTMLIFrameElement | null>(null);

function play() {
  playing.value = true;
}

// The game receives the keyboard while its frame has the focus.
function focusGame() {
  frame.value?.contentWindow?.focus();
}
</script>

<template>
  <div class="demo-player">
    <iframe
      v-if="playing"
      ref="frame"
      :src="withBase(`/play/${props.name}/`)"
      :title="props.title"
      @load="focusGame"
    ></iframe>
    <button v-else type="button" class="demo-start" @click="play">
      <img :src="withBase(props.poster)" alt="" />
      <span class="demo-label">Play {{ props.title }}</span>
    </button>
  </div>
</template>

<style scoped>
.demo-player {
  position: relative;
  aspect-ratio: 16 / 9;
  margin: 16px 0;
  border-radius: 8px;
  overflow: hidden;
  background: #000;
}

.demo-player iframe,
.demo-start {
  display: block;
  width: 100%;
  height: 100%;
  border: 0;
}

.demo-start {
  position: relative;
  padding: 0;
  cursor: pointer;
  background: #000;
}

.demo-start img {
  width: 100%;
  height: 100%;
  object-fit: contain;
  opacity: 0.55;
  image-rendering: pixelated;
}

.demo-label {
  position: absolute;
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
  padding: 10px 22px;
  border-radius: 20px;
  font-weight: 600;
  color: #fff;
  background: var(--vp-button-brand-bg);
}

.demo-start:hover .demo-label,
.demo-start:focus-visible .demo-label {
  background: var(--vp-button-brand-hover-bg);
}
</style>
