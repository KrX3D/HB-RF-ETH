// Small building blocks with the markup of Bootstrap 4, available on all pages

import UiAlert from "./alert.vue";
import UiCard from "./card.vue";
import UiCollapse from "./collapse.vue";
import UiFormGroup from "./form-group.vue";
import UiInput from "./input.vue";
import UiRadioGroup from "./radio-group.vue";

export default {
  install(app) {
    for (const component of [UiAlert, UiCard, UiCollapse, UiFormGroup, UiInput, UiRadioGroup]) {
      app.component(component.name, component);
    }
  }
};
