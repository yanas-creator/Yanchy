# CronScheduler — Yanchy

Petit ordonnanceur quotidien inspiré de `crontab`, adapté au Deep Sleep.

## Déclarer une tâche

Dans `src/defines.h`, activer et paramétrer la tâche :

```cpp
#define CRON_METEO_ENABLED       1
#define CRON_METEO_HOUR          7
#define CRON_METEO_MINUTE        0
#define CRON_METEO_MIN_BATTERY   10
```

Les tâches applicatives sont déclarées dans `src/CronJobs.cpp`, via
`configureCronJobs()`. `Yanchy::setup()` ne fait qu'appeler cette fonction.

Pour ajouter une tâche, ajouter ses `#define` dans `defines.h`, puis un appel
à `addDailyJob()` dans `CronJobs.cpp` avec son nom, son heure, sa minute,
son seuil de batterie et son callback.

## Fonctionnement

- `CronScheduler` enregistre chaque échéance auprès de `AlarmHandler`.
- `AlarmHandler` programme le prochain réveil RTC, comme pour les alarmes système.
- Au réveil, `runDue()` compare l'heure locale et lance les tâches correspondantes.
- Le jour de dernière exécution de chaque tâche est conservé en `RTC_DATA_ATTR`.
- Une tâche ne s'exécute donc qu'une fois par jour, même en cas de réveil répété.
- Si la batterie est sous le seuil, la tâche est ignorée ce jour-là au réveil prévu.
- Après une tâche exécutée, `Yanchy` relit les données/horaires avant de repartir en Deep Sleep.

## Limites volontaires de cette première version

La syntaxe prend en charge les tâches quotidiennes à heure/minute fixes.
Elle ne gère pas encore les plages, intervalles, jours de semaine ou expressions
complètes de crontab Unix. `CRON_MAX_JOBS` définit le nombre maximal de tâches.
