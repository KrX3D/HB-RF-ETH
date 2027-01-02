<template>
  <div class="card mb-3">
    <h6 class="card-header bg-secondary text-white">{{ title }}</h6>
    <div class="card-body">
      <slot></slot>
    </div>
  </div>
</template>

<script>
export default {
  name: "UiCard",
  props: {
    title: { type: String, required: true }
  }
};
</script>
