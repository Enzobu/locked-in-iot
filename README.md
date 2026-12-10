# Locked-In — firmware des cartes de casiers

Firmware des cartes qui pilotent les portes des casiers connectés Locked-In. Une
carte est installée dans une baie, garde une connexion WebSocket ouverte vers le
backend ([`Enzobu/locked-in-backend`](https://github.com/Enzobu/locked-in-backend)),
ouvre les portes sur commande signée et remonte l'état de chaque porte.

Le **backend fait référence** pour le protocole : `docs/locker-websocket.md` du
backend. Ce dépôt le suit (protocole version 1).

## Matériel cible

- **ESP8266**, module ESP-12E sur carte NodeMCU LoLin (`board = esp12e`). Le
  firmware ne vise pas l'ESP32, contrairement à ce que disent certains documents
  plus anciens du projet.
- Par porte : une gâche ou serrure électrique à bobine, commandée par un
  Darlington **TIP120**, et un **capteur à effet Hall** (aimant sur la porte).
- Schéma complet : [`plan d'adressage/locked'in_iot_schema.fzz`](plan%20d'adressage/)
  (Fritzing, composants dans `fritzing_components/`).

### Câblage

| Porte (`channel`) | Bobine : base du TIP120 | Capteur Hall |
|---|---|---|
| 1 | `D1` (GPIO5) | `D5` (GPIO14) |
| 2 | `D2` (GPIO4) | `D6` (GPIO12) |

- **Bobine** : la broche passe à `HIGH` pendant l'impulsion d'ouverture (500 ms),
  à travers la résistance de base (1 kΩ sur le schéma). Le TIP120 commute la
  bobine sur l'alimentation externe (jack), avec une diode de roue libre aux
  bornes de la bobine. Masse commune avec l'ESP8266.
- **Capteur** : entrée en `INPUT_PULLUP`. `LOW` = aimant présent = porte
  **fermée**, `HIGH` = porte **ouverte**.
- Éviter `D3`, `D4`, `D8` (broches de démarrage de l'ESP8266) et `D0` (pas de
  pull-up interne) pour ajouter des portes.

**Ajouter une porte** : ajouter une ligne dans `DOOR_PINS`
(`src/config/doors.h`). Son `channel` est sa position dans le tableau, à partir
de 1 ; le nombre de portes suit. Côté backend, déclarer autant de canaux sur la
carte (`channelCount`) et câbler le casier sur ce canal.

## Organisation du code

```
src/
  main.cpp               setup() / loop(), rien de bloquant
  board.cpp              portes, file des commandes, événements, heartbeat
  hardware/door.cpp      une porte : bobine + capteur (E/S Arduino)
  net/backend_link.cpp   WebSocket ws/wss, identify, reconnexion
  net/wifi_manager.cpp   Wi-Fi non bloquant, heure NTP (pour TLS)
  config/                secrets.example.h, doors.h, ca_certs.h, config.h
lib/lockedin/            logique pure, sans Arduino, testée sur l'hôte :
  protocol.*             parsing (ArduinoJson) et écriture des messages
  command_signature.*    clé dérivée et signature HMAC-SHA256
  sha256.*               SHA-256 / HMAC portables
  command_gate.*         ordre des vérifications d'une commande
  replay_guard.*         correlationId déjà vus
  server_clock.h         heure du serveur (welcome) + uptime 64 bits
  door_logic.*           anti-rebond, séquence d'ouverture, file
test/                    tests natifs Unity (pio test -e native)
bruno/                   requêtes de l'API admin du backend (enrôlement, test)
```

## Configuration : `src/config/secrets.h`

Copier `src/config/secrets.example.h` en `src/config/secrets.h` (ignoré par git)
et le remplir. **Ne jamais committer ce fichier.**

| Constante | Rôle |
|---|---|
| `WIFI_SSID`, `WIFI_PASSWORD` | Wi-Fi de la baie |
| `WS_HOST`, `WS_PORT`, `WS_PATH` | Serveur WebSocket. Prod : `api.<domaine>`, `443`, `/locker-ws` |
| `WS_USE_TLS` | `1` en production (`wss://`), `0` seulement en dev local |
| `DEVICE_ID` | `identifier` de la carte dans le backend |
| `DEVICE_SECRET` | Secret de la carte, donné une seule fois par le backend |
| `WS_CA_CERTS` (facultatif) | CA racines PEM à épingler à la place de Let's Encrypt |

Sans `secrets.h`, le firmware compile quand même avec les valeurs d'exemple
(backend local, carte de fixtures `dev-device`) et un avertissement : utile pour
vérifier une compilation, à ne jamais flasher en production.

## Compiler, tester, flasher

[PlatformIO](https://platformio.org/) est nécessaire :

```bash
python3 -m venv .venv && .venv/bin/pip install platformio   # ou : uv venv && uv pip install platformio
.venv/bin/pio run                    # compile le firmware (env esp12e)
.venv/bin/pio test -e native         # tests de la logique pure, sur l'hôte (gcc requis)
.venv/bin/pio run -t upload          # flashe la carte branchée en USB
.venv/bin/pio device monitor         # journal série, 115200 bauds
```

Les tests natifs couvrent le parsing des commandes, la signature (avec des
vecteurs produits par le code PHP du backend), l'expiration, le rejeu, l'ordre
des vérifications, la sérialisation des messages, l'anti-rebond et la séquence
d'ouverture. Sans gcc sur la machine, ils tournent dans un conteneur :

```bash
docker run --rm -v "$PWD:/w" -w /w python:3.12 sh -c 'pip install -q platformio && pio test -e native'
```

## Enrôler une carte auprès du backend

Les requêtes correspondantes sont dans `bruno/` (environnement `local`, renseigner
`adminPassword`). Toutes demandent un compte administrateur (`ROLE_ADMIN`).

1. **Se connecter** : `POST /api/admin/login` (`email`, `password`) ; le JWT
   renvoyé (`token`) sert d'en-tête `Authorization: Bearer` pour la suite.
2. **Enregistrer la carte** : `POST /api/admin/locker-devices` avec
   `{"identifier": "bay-1-board-1", "lockerBayId": <baie>, "channelCount": 2}`.
   L'identifiant ne contient que lettres, chiffres et `._:-`. La réponse contient
   le **`secret`, affiché une seule fois** : le copier tout de suite.
3. **Configurer le firmware** : dans `src/config/secrets.h`,
   `DEVICE_ID` = l'`identifier`, `DEVICE_SECRET` = le `secret`, Wi-Fi et serveur.
4. **Flasher** : `pio run -t upload`, puis `pio device monitor`. On doit voir
   `[WS] Identifie, heure serveur …`. Un `identify_rejected` signifie un
   identifiant ou un secret faux, ou une carte révoquée.
5. **Câbler les casiers** : `PUT /api/admin/lockers/{id}/door` avec
   `{"deviceId": <id de la carte>, "channel": <porte>}` pour chaque casier.
6. **Tester** : `POST /api/admin/lockers/{id}/open` avec `{"reason": "…"}` ouvre
   la porte de bout en bout ; `GET /api/admin/locker-events` montre les
   `door_opened` / `door_closed`.

**En local** : backend lancé par `docker compose` avec
`DEV_BIND_ADDRESS=0.0.0.0`, `WS_HOST` = IP de la machine, `WS_PORT` = `15437`,
`WS_PATH` = `/`, `WS_USE_TLS` = `0`. Les fixtures donnent à la carte `dev-device`
le secret `dev-device-fixture-secret`.

### Rotation du secret et du certificat

- **Secret** : `POST /api/admin/locker-devices/{id}/rotate-secret` émet un
  nouveau secret (affiché une fois) ; l'ancien cesse de marcher et la carte est
  déconnectée (`secret_rotated`, code 4001). Mettre le nouveau secret dans
  `secrets.h` et reflasher la carte par USB. La carte refusée retente toutes les
  60 s. **Carte perdue ou volée** : `POST …/revoke`.
- **Certificat** : la carte épingle les **CA racines** Let's Encrypt
  (ISRG Root X1, valide jusqu'en 2035, et ISRG Root X2, jusqu'en 2040), pas le
  certificat du serveur : le renouvellement automatique tous les 90 jours par
  Caddy ne demande rien. Attention : par défaut Caddy peut se rabattre sur
  ZeroSSL si Let's Encrypt échoue, et la carte refuserait alors le certificat.
  Forcer Let's Encrypt dans la configuration Caddy de production
  (option globale `cert_issuer acme`, à faire avec Enzobu/locked-in-backend#80),
  ou, si le serveur change d'autorité, définir `WS_CA_CERTS` et reflasher.
- Pas d'OTA pour l'instant : toute rotation passe par un flash USB.

## Protocole

Messages JSON, une trame texte par message. Référence :
`docs/locker-websocket.md` du backend. Tous les horodatages sont des secondes
Unix.

| Sens | Message |
|---|---|
| carte → serveur | `{"type":"identify","deviceId":"…","secret":"…","firmware":"0.2.0"}` dès la connexion |
| serveur → carte | `{"type":"welcome","deviceId":"…","protocol":1,"serverTime":<s>}` |
| serveur → carte | `{"type":"command","correlationId":"…","action":"open","channel":<porte>,"expiresAt":<s>,"signature":"<hex>"}` |
| carte → serveur | `{"type":"command_result","channel":<porte>,"status":"opened"\|"already_open"\|"failed","error":"jammed","correlationId":"…"}` (`error` seulement si `failed`) |
| carte → serveur | `{"type":"error","error":"<code>","correlationId":"…"}` : commande refusée |
| carte → serveur | `{"type":"door_opened","channel":<porte>}` / `{"type":"door_closed","channel":<porte>}` |
| carte → serveur | `{"type":"heartbeat","doors":[{"channel":1,"state":"open"\|"closed"},…]}` après `welcome` puis toutes les 30 s |
| serveur → carte | `{"type":"ping"}` ; la carte répond `{"type":"pong"}` |
| serveur → carte | `{"type":"error","error":"identify_rejected"\|"secret_rotated"\|"credentials_revoked"\|…}` |

- **`channel`** : index de la porte sur la carte, à partir de 1 (ligne de
  `DOOR_PINS`), jamais l'id du casier en base.
- **Réponse** : toute commande reçue obtient exactement une réponse portant son
  `correlationId` : `command_result` si la porte a été actionnée, sinon `error`.

### Vérifications d'une commande et codes d'erreur

Dans cet ordre, la première qui échoue donne le code renvoyé :

| Code | Cause |
|---|---|
| `invalid_message` | champ manquant ou mal typé (`channel` et `expiresAt` entiers, `correlationId` non vide ≤ 64 caractères, `action` chaîne) |
| `invalid_signature` | signature absente ou fausse |
| `command_expired` | `expiresAt` dépassé, ou heure inconnue (pas encore de `welcome`) |
| `command_replayed` | `correlationId` déjà accepté (gardé 60 s au moins) |
| `unsupported_action` | `action` autre que `open` |
| `invalid_channel` | canal hors de `1..DOOR_COUNT` |
| `busy` | file d'attente pleine (4 commandes) |
| `command_expired` | expirée pendant l'attente d'une autre ouverture |

Puis la porte est actionnée : `already_open` si le capteur la voit déjà
ouverte, sinon impulsion de 500 ms, contrôle 300 ms après, nouvel essai après
1 s ; `opened`, ou `failed` avec `error: "jammed"` après deux essais.

### Signature

```
clé       = HMAC-SHA256(clé = DEVICE_SECRET, message = "locked-in/command-signing/v1")
signature = hex(HMAC-SHA256(clé = clé, message = "v1\n<deviceId>\n<correlationId>\n<action>\n<channel>\n<expiresAt>"))
```

Comparée à temps constant. Le vecteur de test de la doc du backend et trois
autres, générés par son code PHP (`DeviceSecret`, `CommandSigner`), sont dans
`test/test_signature`.

## Décisions

- **Heure** : l'expiration est vérifiée avec l'heure du serveur reçue dans
  `welcome`, plus l'uptime de la carte (compteur 64 bits : pas de souci au
  bout des 49 jours de `millis()`). Sans `welcome`, toute commande est refusée.
  NTP ne sert qu'à valider les dates du certificat TLS ; la connexion `wss`
  attend donc la première réponse NTP.
- **Une ouverture à la fois** : les commandes valides passent par une file
  (4 places) et les bobines ne sont jamais alimentées en même temps, pour ne pas
  faire chuter l'alimentation. Une commande expirée pendant l'attente est
  refusée (`command_expired`) au lieu d'ouvrir une porte que le client ne
  surveille plus.
- **Aucun `delay()` dans la boucle** : impulsion, attente et nouvel essai sont
  une machine à états ; les capteurs restent surveillés pendant une ouverture
  et pendant les coupures réseau.
- **Événements de porte** : capteur filtré (50 ms d'anti-rebond), un événement
  par changement, ouverture commandée ou non. Ils ne sont envoyés qu'une fois
  identifiée ; ceux perdus pendant une coupure sont rattrapés par le heartbeat
  envoyé juste après `welcome`.
- **Reconnexion** : toutes les 5 s, toutes les 60 s après un refus
  d'identification. Ping WebSocket toutes les 15 s pour détecter une connexion
  morte.
- **Le secret n'est jamais écrit sur le port série** (le message `identify`
  n'est pas journalisé).
- **SHA-256 / HMAC embarqués** dans `lib/lockedin` plutôt que BearSSL : le même
  code tourne sur la carte et dans les tests natifs.
