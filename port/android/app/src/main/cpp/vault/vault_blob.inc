// Public repository placeholder for port/android/app/src/main/cpp/vault/vault_blob.inc.
// Real release secrets (community link, YouTube link, donation QRIS image, and log-report credentials)
// are never committed to the public repository. Generate a real vault_blob.inc locally before building
// a signed release APK with:
//
//   python port/android/tools/gen_vault.py --props <keystore.properties> --qris <qris.jpg> \
//       --link <url> --youtube <url> --report-props <telegram_report.properties>
//
// With this placeholder, vault::Open() safely fails integrity verification and returns NULL.

static const uint8_t kSaltLo[32] = {0};
static const uint8_t kSaltHi[32] = {0};

static const uint8_t kCtLink[1] = {0};
static const uint8_t kDigestLink[32] = {0};

static const uint8_t kCtQris[1] = {0};
static const uint8_t kDigestQris[32] = {0};

static const uint8_t kCtYoutube[1] = {0};
static const uint8_t kDigestYoutube[32] = {0};

static const uint8_t kCtReportToken[1] = {0};
static const uint8_t kDigestReportToken[32] = {0};

static const uint8_t kCtReportChat[1] = {0};
static const uint8_t kDigestReportChat[32] = {0};
