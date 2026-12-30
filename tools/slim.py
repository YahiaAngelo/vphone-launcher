"""Slim devices: services of iOS that an app under test seldom needs do not start. That saves memory and makes a start faster. Each device has a list of its own, which launchd reads when it starts:
var/db/com.apple.xpc.launchd/disabled.plist. The categories and what goes missing without them are from simslim (https://github.com/MobAI-App/simslim, MIT License, Copyright (c) 2026 Interlap), which does this
for Apple's simulators; "hardware" is ours, for an iPhone starts more than a simulator. Not in it is what iOS asks for again and again when it is missing: navd, sleepd, dmd, intelligentroutingd. Nor nanoregistryd, the register of Apple Watches: tccd waits for it at the first question about a permission, and so does the app that asked (a new device's Safari, until iOS ended it). A service can be in several categories: it stays as long as one of them does."""
import glob, os, plistlib
# Apple's apps that a new slim device goes without, about as Xcode's simulator. They are on each device's own disk, as a user may delete them. All of them com.apple.*
APPS = '''podcasts Music freeform findmy Bridge iBooks journal Home mobilenotes Fitness weather mobilemail AppStore Translate VoiceMemos tv news measure games stocks calculator tips mobiletimer facetime MobileStore
    compass Magnifier camera'''.split()
CATEGORIES = {      # name: (title, what does not work without it, the services, all of them com.apple.*)
    'widgets': ('Widgets & Wallpaper', 'Home and Lock Screen widgets, wallpaper posters, and Live Activities stop updating.',
        '''PosterBoard chronod liveactivitiesd linkd'''),
    'siri': ('Siri & Intelligence', 'Siri, speech features, and Apple Intelligence services are unavailable.',
        '''assistant_cdmd assistant_service siriactionsd siriinferenced siriknowledged sirittsd siri.context.service siri.acousticsignature corespeechd voiced voicebankingd speechmodeltrainingd
        intelligenceplatformd intelligencecontextd intelligenceflowd intelligencetasksd generativeexperiencesd knowledgeconstructiond naturallanguaged textunderstandingd modelcatalogd modelmanagerd
        mlhostd mlruntimed suggestd parsecd parsec-fbf proactiveeventtrackerd'''),
    'search': ('Spotlight & Search', 'Spotlight and Settings search return no results, and Recents in Files and the document picker fails to load.',
        '''searchd searchtoold spotlightknowledged spotlightknowledged.updater corespotlightservice'''),
    'icloud': ('iCloud & Apple Account', 'iCloud sync, Apple Account, Keychain, and backup workflows will not work.',
        '''appleaccountd appleaccounttransparencyd appleidsetupd akd amsaccountsd amsengagementd amsondevicestoraged cloudd cloudphotod ckdiscretionaryd cloudsettingssyncagent bird syncdefaultsd cdpd
        sosd SecureBackupDaemon TrustedPeersHelper protectedcloudstorage.protectedcloudkeysyncing icloudmailagent icloudsubscriptionoptimizerd communicationtrustd'''),
    'store': ('App Store, Push & Media', 'Remote push notifications and StoreKit or App Store testing will not work.',
        '''appstored appstorecomponentsd apsd itunescloudd itunesstored storekitd amsaccountsd amsengagementd amsondevicestoraged passd financed videosubscriptionsd assetsubscriptiond musicd'''),
    'pim': ('Mail, Calendar & Contacts', 'Contacts, Calendar, Reminders, and Mail-backed pickers or sync may fail.',
        '''email.maild exchangesyncd dataaccess.dataaccessd calaccessd remindd contactsd contacts.postersyncd peopled'''),
    'web': ('Safari Sync & Web Services', 'Universal links and Safari sync or background web services will not work.',
        '''SafariBookmarksSyncAgent Safari.History Safari.passwordbreachd Safari.SafeBrowsing.Service safarifetcherd WebBookmarks.webbookmarksd webkit.adattributiond webkit.webpushd webprivacyd swcd'''),
    'family': ('Family & Screen Time', 'Family Sharing, Screen Time, and usage tracking stop working.',
        '''familycircled FamilyControlsAgent familynotification askpermissiond asktod ScreenTimeAgent ScreenTimeSettingsAgent UsageTrackingAgent'''),
    'health': ('Health, Home & Fitness', 'HealthKit, HomeKit, and Fitness integrations will not work.',
        '''healthd healthappd healthcontentd healtheventsd healthrecordsd finhealthd homed homeeventsd fitcore fitcore.session fitnesscoachingd fitnessintelligenced activityawardsd activitysharingd'''),
    'photos': ('Photos & Media Analysis', 'Photo picker, Photos-library workflows, and media analysis may fail.',
        '''photoanalysisd photosface mediaanalysisd mediaanalysisd.service mediastream.mstreamd medialibraryd assetsd assetsd.nebulad'''),
    'apps': ('News, Weather, Maps & Games', 'News, Weather, Maps background data, and game-controller services are unavailable.',
        '''newsd weatherd Maps.mapssyncd Maps.mapspushd Maps.geocorrectiond maps.destinationd MapKit.SnapshotService jetpackassetd tipsd gamesaved GameController.gamecontrollerd'''),
    'messaging': ('Messaging & FaceTime', 'iMessage, FaceTime, and related identity services will not work.',
        '''identityservicesd ids_simd imautomatichistorydeletionagent imcore.imtransferagent imdpersistence.IMDPersistenceAgent facetimemessagestored telephonyutilities.callservicesd'''),
    'connectivity': ('Sharing & Device Connectivity', 'AirDrop, Continuity, CarPlay, Watch, and Find My connectivity will not work.',
        '''rapportd companiond carkitd wcd tvremoted avatarsd stickersd sociallayerd announced findmy.findmylocated'''),
    'telemetry': ('Ads, Diagnostics & Telemetry', 'DeviceCheck plus analytics, diagnostics, and feedback services are unavailable.',
        '''ap.adprivacyd ap.promotedcontentd diagnosticextensionsd feedbackd rtcreportingd securityuploadd geoanalyticsd triald followupd purplebuddy.budd devicecheckd'''),
    'mdm': ('Device Management', 'Declarative device management, and MDM or configuration-profile workflows that use it, will not work.',
        '''remotemanagementd RemoteManagementAgent managedassetsd'''),
    'other': ('Other Background Services', 'Wallet, App Clips, accessibility asset downloads, merchant, business, and miscellaneous background services are unavailable.',
        '''financed passd merchantd coreidvd businessservicesd deviceaccessd replicatord linkd ind storagedatad StatusKitAgent countryd mobileassetd managedconfiguration.passcodenagd
        accessibility.axassetsd ClipServices.clipserviced'''),
    'hardware': ('Watch, Find My, NFC, repair, updates', 'What needs a real iPhone, an Apple Watch or AirTags: pairing, Find My, NFC, software updates, private relay.',
        '''icloud.searchpartyd routined PerfPowerServices cloudpaird analyticsd analyticsagent transparencyd wirelessinsightsd PowerUIAgent WirelessRadioManager milod safetyalertsd
        icloud.findmydeviced findmy.findmybeaconingd icloud.fmflocatord nanoregistrylaunchd nanoprefsyncd.2 nanotimekitcompaniond nanobackupd nanosystemsettingsd nptocompaniond
        visioncompaniond frauddefensed symptomsd symptomsd-diag watchlistd audioanalyticsd ospredictiond anomalydetectiond powerexperienced uarpd uarpassetmanagerd accessoryupdaterd bluetoothuserd
        managedappdistributiond mobilerepaird corerepaird dt.remotepairingdeviced mobile.softwareupdated softwareupdateservicesd appplaceholdersyncd CommCenterMobileHelper softposreaderd ndoagent
        batteryintelligenced memory-maintenance cmfsyncagent nfcd seld seserviced atc ptpd OTACrashCopier watchpresenced timesync.audioclocksyncd magicswitchd.companion MobileInternetSharing
        languageassetd imagent biomesyncd networkserviceproxy'''),
}
def off(keep=()): return {'com.apple.' + s for c in CATEGORIES if c not in keep for s in CATEGORIES[c][2].split()} - {'com.apple.' + s for c in keep for s in CATEGORIES[c][2].split()}
def write(device, keep):
    """Before a device starts. keep: the categories that stay on, or None for a device with everything. The file `slim` beside launchd's holds what was switched off here; the rest of launchd's list stays as it is."""
    f = device + '/data/var/db/com.apple.xpc.launchd/disabled.plist'; mine = os.path.dirname(f) + '/slim'; now = off(keep) if keep is not None else set()
    try: was = set(open(mine).read().split())
    except FileNotFoundError: was = set()
    try: l = plistlib.load(open(f, 'rb'))
    except FileNotFoundError: l = {}
    new = {k: v for k, v in l.items() if k not in was} | dict.fromkeys(now, True)
    os.makedirs(os.path.dirname(f), exist_ok=True)
    if now | was: open(mine, 'w').write('\n'.join(sorted(now | was)))            # first, so that nothing stays off by accident
    if new != l:
        with open(f + '.new', 'wb') as o: plistlib.dump(new, o)
        os.replace(f + '.new', f)
    if now: open(mine, 'w').write('\n'.join(sorted(now)))
    elif was: os.unlink(mine)
def apps(device):
    """The folders of those of APPS that a device has on its disk."""
    r = []
    for p in glob.glob(device + '/data/var/containers/Bundle/Application/*/*.app/Info.plist'):
        with open(p, 'rb') as f: i = plistlib.load(f).get('CFBundleIdentifier', '')
        if i.removeprefix('com.apple.') in APPS and i.startswith('com.apple.'): r.append(os.path.dirname(os.path.dirname(p)))
    return r
def without_apps(device, wipe):
    """Takes APPS from the disk of a device that is off, and the register of apps, which iOS then makes anew: that takes the next start some two minutes, once. Without that the icons stay, empty."""
    gone = apps(device)
    for p in gone: wipe(p)
    for p in glob.glob(device + '/data/var/mobile/Containers/Data/InternalDaemon/*/Library/Caches/com.apple.LaunchServices-*.csstore'): os.unlink(p)
    return len(gone)
