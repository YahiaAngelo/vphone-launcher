#!/usr/bin/env python3
"""newdata.py SYSTEM OUT: the disk of a phone that was never used, made of what Apple's system itself ships for it (SYSTEM/fresh), as a restore does.

iOS fills in the rest when it starts for the first time. Only its user is made here, which on an iPhone the restore does: "mobile", with the personas that every
iPhone has, under numbers of its own. On btrfs OUT becomes a subvolume with another at var/mobile (iOS wants its users on a volume of their own); elsewhere
both are folders, and the engine tells them apart (src/mem.cpp)."""
import os, plistlib, shutil, subprocess, sys, uuid
def packed(x): return plistlib.dumps(x, fmt=plistlib.FMT_BINARY, sort_keys=False)
def count(l): return {'BLOB': packed(l), 'NUMENT': len(l)}
def user(d):
    me = str(uuid.uuid4()).upper(); u = lambda kind, who: f'FEEDEEEE-DDDD-CCCC-BBBB-{kind}{who}'; mine = '000001F5'; none = '00000000'
    apps = ['com.apple.CloudKit.ShareBear', 'com.apple.DocumentsApp', 'com.apple.Preferences', 'com.apple.mobilemail', 'com.apple.mobilenotes', 'com.apple.siri']
    system = lambda n, who: {'UserPersonaType': 3, 'UserPersonaID': n, 'UserPersonaNickName': 'System', 'UserPersonaBundleIDS': apps, 'UserPersonaUniqueString': u('3333', who)}
    default = lambda n, who: {'UserPersonaType': 5, 'UserPersonaID': n, 'UserPersonaNickName': 'Default', 'UserPersonaUniqueString': u('5555', who)}
    personas = {me: packed(count([system(100, mine), {'UserPersonaNickName': 'Universal', 'UserPersonaBundleIDS': ['com.apple.mobilecal', 'com.apple.mobilenotes'], 'UserPersonaType': 4},
        {'UserPersonaType': 0, 'UserPersonaID': 1000, 'UserPersonaNickName': 'Personal', 'UserPersonaObserverService': ['com.apple.rapportd.personaobserver', 'com.apple.searchd.personaobserver'], 'UserPersonaUniqueString': u('0000', mine)}, default(200, mine)])),
        'FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF': packed(count([system(99, none), default(199, none)]))}
    K = 'MKBUserSession'; s = {K + 'LibinfoHomeDir': '/var/mobile', 'MKBUserTypeKey': 'UserSessionOther', K + 'isAdminKey': True, K + 'Dirty': False, K + 'LoginUser': False, K + 'ID': 501, K + 'GroupID': 501, K + 'Foreground': True,
        K + 'VolumeDeviceNode': 'disk1s7', K + 'UUID': me, K + 'AlternateUUID': str(uuid.uuid4()).upper(), K + 'Language': 'en_US', K + 'NeedsMount': True, K + 'VolumeUUID': '61706673-7575-6964-0002-766F6C756D06', K + 'VolumeFSType': 'UserVolumeAPFSNative', K + 'isPrimary': True}
    for n in ('FirstName', 'LastName', 'ShortName', 'DisplayName', 'Name'): s[K + n] = 'mobile'
    os.makedirs(d + '/backup', 0o700); os.chmod(d, 0o700)
    open(d + '/persona.kb', 'wb').write(packed({'UsePersonaGenerationID': 1, 'UserPersonaDictionary': personas, 'UsePersonaManifestVersion': 1}))
    open(d + '/usersession.kb', 'wb').write(packed({**count([s]), 'DEVICECONFIG': 0, 'BOOTEDUSER': 0}))
def settings(var):
    def put(path, who, **values):
        d = os.path.dirname(var + path); new = [d] if not os.path.isdir(d) else []; os.makedirs(d, exist_ok=True); open(var + path, 'wb').write(packed(values))
        for f in new + [var + path]: os.setxattr(f, 'user.ios', b'%d %d' % (who, who))
        os.chmod(var + path, 0o644 if who == 0 else 0o600)
    # "Hello" and the questions after it are done
    put('/mobile/Library/Preferences/com.apple.purplebuddy.plist', 501, SetupDone=True, SetupFinishedAllSteps=True, ForceNoBuddy=True, SetupVersion=11, setupMigratorVersion=13)
    put('/mobile/Library/Preferences/com.apple.coreanimation.plist', 501, CAEnableMedina=False)   # the light for camera and microphone comes from iOS itself: a protected part of a real phone draws it
    put('/mobile/Library/Preferences/.GlobalPreferences.plist', 501, AppleLanguages=['en'], AppleLocale='en_US')
def main(system, out):
    sub = lambda p: shutil.which('btrfs') and subprocess.run(['btrfs', 'subvolume', 'create', p], capture_output=True).returncode == 0 or os.mkdir(p); src = system + '/fresh'
    sub(out); os.makedirs(out + '/private/var'); os.mkdir(out + '/tmp'); os.chmod(out + '/tmp', 0o1777); open(out + '/console.log', 'w').close()
    os.mkdir(out + '/var'); sub(out + '/var/mobile'); subprocess.run(['cp', '-a', '--reflink=auto', src + '/.', out + '/var/'], check=True)
    subprocess.run(['chmod', '-R', 'u+rwX', out + '/var'], check=True); os.setxattr(out + '/var/mobile', 'user.ios', b'501 501'); user(out + '/var/keybags'); settings(out + '/var')
if __name__ == '__main__': main(*sys.argv[1:3])
