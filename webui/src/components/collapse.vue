<template>
  <Transition
    enter-active-class="collapsing"
    leave-active-class="collapsing"
    @enter="grow"
    @after-enter="finish"
    @leave="shrink"
    @after-leave="finish"
  >
    <div v-show="open" :class="{ collapse: !moving, show: open && !moving }">
      <slot></slot>
    </div>
  </Transition>
</template>

<script>
export default {
  name: "UiCollapse",
  props: {
    open: Boolean
  },
  data() {
    return {
      moving: false
    };
  },
  watch: {
    // before the DOM changes: .collapse without .show would hide the element at once
    open() {
      this.moving = true;
    }
  },
  methods: {
    grow(el) {
      el.style.height = 0;
      el.offsetHeight; // start the transition from here
      el.style.height = el.scrollHeight + "px";
    },
    shrink(el) {
      // .collapsing already sets the height to 0
      el.style.transition = "none";
      el.style.height = el.scrollHeight + "px";
      el.offsetHeight;
      el.style.transition = "";
      el.style.height = 0;
    },
    finish(el) {
      el.style.height = "";
      this.moving = false;
    }
  }
};
</script>
