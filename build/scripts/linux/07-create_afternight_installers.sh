#!/bin/bash
cd "$(dirname "${BASH_SOURCE[0]}")"

echo ****************07-create_afternight_installers****************

# The packager states no version of its own: it is handed the one the application states.
APP_VERSION="$(sed -n 's/.*kProductVersion\[\] = "\([0-9.]*\)".*/\1/p' ../../../src/AfterNightShellCore/core/ApplicationSession.h)"
if [ -z "$APP_VERSION" ]; then
    echo "src/AfterNightShellCore/core/ApplicationSession.h states no kProductVersion"
    exit 1
fi
export APP_VERSION

pushd ../../../installer
./linux_packager.sh
popd

echo Done!