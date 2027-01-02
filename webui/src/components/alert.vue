<template>
  <Transition name="ui-fade" :css="dismissible">
    <div
      v-if="visible"
      role="alert"
      aria-live="polite"
      aria-atomic="true"
      :class="['alert', 'alert-' + variant, { 'alert-dismissible': dismissible }]"
    >
      <button v-if="dismissible" type="button" class="close" aria-label="Close" @click="dismiss">×</button>
      <slot></slot>
    </div>
  </Transition>
</template>

<script>
export default {
  name: "UiAlert",
  props: {
    variant: { type: String, required: true },
    // a number shows the alert for that many seconds
    show: { type: [Boolean, Number], default: false },
    dismissible: Boolean
  },
  emits: ["dismissed", "count-down"],
  data() {
    return {
      visible: false,
      secondsLeft: 0
    };
  },
  watch: {
    show: {
      immediate: true,
      handler(value) {
        // the parent passes the value of count-down back in
        if (this.visible && typeof value == "number" && value == this.secondsLeft) return;
        clearTimeout(this.timer);
        this.visible = !!value;
        this.secondsLeft = typeof value == "number" ? value : 0;
        if (this.secondsLeft > 0) this.timer = setTimeout(this.tick, 1000);
      }
    }
  },
  beforeUnmount() {
    clearTimeout(this.timer);
  },
  methods: {
    tick() {
      this.secondsLeft--;
      this.$emit("count-down", this.secondsLeft);
      if (this.secondsLeft > 0) this.timer = setTimeout(this.tick, 1000);
      else this.dismiss();
    },
    dismiss() {
      clearTimeout(this.timer);
      this.visible = false;
      this.$emit("dismissed");
    }
  }
};
</script>

<style lang="css">
.ui-fade-enter-active,
.ui-fade-leave-active {
  transition: opacity 0.15s linear;
}

.ui-fade-enter-from,
.ui-fade-leave-to {
  opacity: 0;
}
</style>
