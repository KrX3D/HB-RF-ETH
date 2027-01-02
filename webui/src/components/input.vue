<script>
import { h, vModelText, withDirectives } from "vue";

export default {
  name: "UiInput",
  props: {
    modelValue: { type: [String, Number], default: "" },
    type: { type: String, default: "text" },
    invalid: Boolean
  },
  emits: ["update:modelValue"],
  render() {
    const input = h("input", {
      type: this.type,
      class: ["form-control", { "is-invalid": this.invalid }],
      "aria-invalid": this.invalid || null,
      "onUpdate:modelValue": value => this.$emit("update:modelValue", value)
    });
    // spaces around a value are never wanted, except in a password; numbers are emitted as numbers
    return withDirectives(input, [[vModelText, this.modelValue, "", { trim: this.type != "password" }]]);
  }
};
</script>
