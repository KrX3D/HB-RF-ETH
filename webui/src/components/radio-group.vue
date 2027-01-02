<template>
  <div role="radiogroup" aria-required="true" class="btn-group-toggle btn-group">
    <label
      v-for="option in options"
      :key="String(option.value)"
      :class="['btn btn-secondary', { active: option.value === modelValue, focus: option.value === focused }]"
    >
      <input
        type="radio"
        :name="name"
        :checked="option.value === modelValue"
        required
        @change="$emit('update:modelValue', option.value)"
        @focus="focused = option.value"
        @blur="focused = null"
      />{{ option.text }}
    </label>
  </div>
</template>

<script>
import { useId } from "vue";

export default {
  name: "UiRadioGroup",
  props: {
    modelValue: { type: [Boolean, Number], required: true },
    // [{ value, text }]
    options: { type: Array, required: true }
  },
  emits: ["update:modelValue"],
  setup() {
    return { name: useId() };
  },
  data() {
    return {
      focused: null
    };
  }
};
</script>
