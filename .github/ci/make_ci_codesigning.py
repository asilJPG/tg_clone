#!/usr/bin/env python3
"""Makes throwaway codesigning data for the unsigned CI build.

The build system needs a provisioning profile for every device build, but the
app is signed ad hoc ("-") and re-signed later by the user (Sideloadly or
AltStore with their own Apple ID). This script takes the fake profiles from
build-system/fake-codesigning, moves them to our own bundle id and team id,
gives them a fresh expiry date and signs them with a key made on the spot.
Nothing here is a real certificate or secret.

Usage: make_ci_codesigning.py SOURCE_DIR DEST_DIR BUNDLE_ID TEAM_ID
"""

import datetime
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile

OFFICIAL_BUNDLE_ID = 'ph.telegra.Telegraph'
OFFICIAL_TEAM_ID = 'C67CF9S4VU'


def replace_ids(value, bundle_id, team_id):
    if isinstance(value, str):
        return value.replace(OFFICIAL_BUNDLE_ID, bundle_id).replace(OFFICIAL_TEAM_ID, team_id)
    if isinstance(value, list):
        return [replace_ids(item, bundle_id, team_id) for item in value]
    if isinstance(value, dict):
        return {replace_ids(key, bundle_id, team_id): replace_ids(item, bundle_id, team_id) for key, item in value.items()}
    return value


def decode_profile(path):
    return subprocess.check_output(
        ['openssl', 'smime', '-inform', 'der', '-verify', '-noverify', '-in', path],
        stderr=subprocess.DEVNULL,
    )


def main():
    if len(sys.argv) != 5:
        print(__doc__)
        return 1
    source_dir, dest_dir, bundle_id, team_id = sys.argv[1:]

    os.makedirs(os.path.join(dest_dir, 'profiles'), exist_ok=True)
    shutil.copytree(os.path.join(source_dir, 'certs'), os.path.join(dest_dir, 'certs'), dirs_exist_ok=True)

    work_dir = tempfile.mkdtemp()
    key_path = os.path.join(work_dir, 'key.pem')
    cert_path = os.path.join(work_dir, 'cert.pem')
    subprocess.check_call([
        'openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
        '-keyout', key_path, '-out', cert_path, '-days', '30',
        '-subj', '/CN=tg_clone CI profile signer',
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    now = datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0, tzinfo=None)
    profiles_dir = os.path.join(source_dir, 'profiles')
    for name in sorted(os.listdir(profiles_dir)):
        if not name.endswith('.mobileprovision'):
            continue
        profile = plistlib.loads(decode_profile(os.path.join(profiles_dir, name)))
        profile = replace_ids(profile, bundle_id, team_id)
        profile.pop('DER-Encoded-Profile', None)
        profile['CreationDate'] = now
        profile['ExpirationDate'] = now + datetime.timedelta(days=365)
        profile['TimeToLive'] = 365
        entitlements = profile.setdefault('Entitlements', {})
        # Debug builds carry get-task-allow; the profile has to allow it.
        entitlements['get-task-allow'] = True
        entitlements.pop('beta-reports-active', None)

        plist_path = os.path.join(work_dir, name + '.plist')
        with open(plist_path, 'wb') as f:
            plistlib.dump(profile, f)
        subprocess.check_call([
            'openssl', 'smime', '-sign', '-binary', '-nodetach',
            '-signer', cert_path, '-inkey', key_path,
            '-outform', 'der', '-in', plist_path,
            '-out', os.path.join(dest_dir, 'profiles', name),
        ])
        print('made profile {} for {}'.format(name, entitlements.get('application-identifier')))

    shutil.rmtree(work_dir)
    return 0


if __name__ == '__main__':
    sys.exit(main())
