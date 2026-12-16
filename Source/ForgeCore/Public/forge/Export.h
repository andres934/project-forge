// Exportación de la API del núcleo.
// En el editor de Unreal, ForgeCore es una DLL aparte y UBT define FORGECORE_API como
// dllexport/dllimport. Fuera del motor (CMake, tests, herramientas) queda vacío.
#pragma once

#ifndef FORGECORE_API
#define FORGECORE_API
#endif
