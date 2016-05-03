#!/bin/bash

DATE=$(date +%Y-%m-%d)

if [ -e build-$DATE ]; then
  echo "  Renaming build-$DATE to build-$DATE~"
  rm -rf build-$DATE~
fi

if [ -e release-$DATE ]; then
  echo "  Renaming release-$DATE to release-$DATE~"
  rm -rf release-$DATE~
fi

echo "Copying build to build-$DATE"
cp -a build build-$DATE
echo "Copying release to release-$DATE"
cp -a release release-$DATE
