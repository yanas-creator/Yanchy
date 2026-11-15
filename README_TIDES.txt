Intégration Tides (perpective2410)

1. Dans platformio.ini ajoute :

lib_deps =
    perpective2410/Tides
    paulstoffregen/Time @ ^1.6.1

build_flags =
    -I src
    ; ou copie StationConfig.h à la racine du projet (à côté de platformio.ini)

2. StationConfig.h active Concarneau (et Brest est toujours inclus).

3. L'option apparaît sous ">Marées" dans le menu principal.
   - Select = horloge plein écran + coefficient
   - Back = retour
