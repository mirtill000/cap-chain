/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_pet_visit.h"

#include "visit_game.h"

#include <assets/assets.h>

AppPetVisit::AppPetVisit()
    : DuoGameApp({
          .name    = "Pet Visit",
          .icon    = &image_app_pet_visit,
          .id      = duo::GameId::PetVisit,
          .caption = "A pet, two homes",
          .theme   = pet_visit::Theme,
          .motion  = false,
      })
{
}

std::unique_ptr<duo::DuoGame> AppPetVisit::createGame()
{
    return std::make_unique<pet_visit::VisitGame>();
}
