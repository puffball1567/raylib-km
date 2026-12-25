import DefaultTheme from "vitepress/theme";
import type { Theme } from "vitepress";
import DemoGallery from "./DemoGallery.vue";
import DemoPlayer from "./DemoPlayer.vue";
import "./style.css";

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component("DemoGallery", DemoGallery);
    app.component("DemoPlayer", DemoPlayer);
  },
} satisfies Theme;
