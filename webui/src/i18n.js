// Texts of the pages. Each component has its own `i18n: { messages: { de, en } }`
// block; $t() reads it and falls back to English, then to the key itself.

const languages = [navigator.language, navigator.language.split("-")[0], "en"];

function lookup(messages, path) {
  return path.split(".").reduce((node, name) => (node == null ? undefined : node[name]), messages);
}

function translate(messages, key, params) {
  const text = languages.map(language => lookup(messages[language], key)).find(value => typeof value == "string");
  if (text === undefined) return key;
  return text.replace(/\{(\w+)\}/g, (placeholder, name) =>
    params && params[name] !== undefined ? params[name] : placeholder
  );
}

// Renders a text whose {placeholders} are filled by the slots of the same name
const TextWithSlots = {
  props: {
    text: { type: String, required: true }
  },
  render() {
    return this.text
      .split(/\{(\w+)\}/)
      .map((part, index) => (index % 2 && this.$slots[part] ? this.$slots[part]() : part));
  }
};

export default {
  install(app) {
    app.config.globalProperties.$t = function(key, params) {
      return translate(this.$options.i18n.messages, key, params);
    };
    app.component("TextWithSlots", TextWithSlots);
  }
};
