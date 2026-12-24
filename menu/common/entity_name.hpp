#pragma once

#include "common/model_name.hpp"

/* What something in the world is called in the lists of the menu, or nullptr when it is in none of them. */
const char *listedName(const ol::Entity &entity);

/* The same, or else what its model is called, or what kind of thing it is. */
void writeEntityName(ol::TextWriter &out, const ol::Entity &entity);

/* "Vehicle", "Person", "Animal" or "Object" */
const char *kindOf(const ol::Entity &entity);
