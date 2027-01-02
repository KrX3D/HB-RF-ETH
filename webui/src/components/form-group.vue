<template>
  <fieldset class="form-group" :aria-labelledby="label ? id + '-label' : null" :aria-describedby="description ? id + '-description' : null">
    <div class="form-row">
      <legend
        :id="label ? id + '-label' : null"
        :class="['col-form-label', label ? 'col-sm-4' : 'col-sm-9']"
        @click="focusInput"
      >{{ label }}</legend>
      <div class="col" ref="content">
        <slot></slot>
        <small v-if="description" :id="id + '-description'" class="form-text text-muted">{{ description }}</small>
      </div>
    </div>
  </fieldset>
</template>

<script>
import { useId } from "vue";

export default {
  name: "UiFormGroup",
  props: {
    // without a label the content is a narrow column on the right, for buttons
    label: { type: String, default: "" },
    description: { type: String, default: "" }
  },
  setup() {
    return { id: useId() };
  },
  methods: {
    focusInput() {
      const inputs = this.$refs.content.querySelectorAll("input:enabled, select:enabled");
      if (inputs.length == 1) inputs[0].focus();
    }
  }
};
</script>
