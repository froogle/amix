#include "language.h"

const Language language_text = {"text", 0, {0}, ""};
const Language language_c = {"c", "//", {0}, "{(["};
const Language language_cpp = {"cpp", "//", {"///", "//!"}, "{(["};
const Language language_python = {"python", "#", {0}, "{([:"};
