#!/bin/bash
set -e
export JAVA_HOME=$HOME/workspace/android-tools/jdk17
export PATH=$JAVA_HOME/bin:$PATH
SDK=$HOME/workspace/android-tools/sdk
BT=$SDK/build-tools/34.0.0
AJAR=$SDK/platforms/android-34/android.jar
APP=$HOME/workspace/gnpe-monitor-tv/app/src/main
OUT=$HOME/workspace/gnpe-monitor-tv/build
rm -rf $OUT && mkdir -p $OUT/classes $OUT/dex $OUT/gen
# resources
$BT/aapt2 compile --dir $APP/res -o $OUT/res.zip
$BT/aapt2 link -o $OUT/app-unsigned.apk -I $AJAR --manifest $APP/AndroidManifest.xml \
  -A $APP/assets --java $OUT/gen --min-sdk-version 26 --target-sdk-version 34 \
  --version-code 6 --version-name 1.5 $OUT/res.zip
# java
javac -source 17 -target 17 -cp $AJAR -d $OUT/classes $(find $APP/java $OUT/gen -name '*.java')
# dex
$BT/d8 --lib $AJAR --min-api 26 --output $OUT/dex $(find $OUT/classes -name '*.class')
cd $OUT && zip -q app-unsigned.apk -j dex/classes.dex && cd - >/dev/null
$BT/zipalign -f -p 4 $OUT/app-unsigned.apk $OUT/app-aligned.apk
# keystore (raz)
KS=$HOME/workspace/gnpe-monitor-tv/gnpe-tv.keystore
if [ ! -f $KS ]; then
  PASS=$(head -c 18 /dev/urandom | base64 | tr -d '/+=')
  echo "$PASS" > $HOME/workspace/gnpe-monitor-tv/keystore-pass.txt
  chmod 600 $HOME/workspace/gnpe-monitor-tv/keystore-pass.txt
  keytool -genkeypair -keystore $KS -alias gnpe-tv -keyalg RSA -keysize 2048 \
    -validity 10000 -storepass "$PASS" -keypass "$PASS" \
    -dname "CN=GNPE Monitor TV, O=MSW, C=PL" >/dev/null 2>&1
fi
PASS=$(cat $HOME/workspace/gnpe-monitor-tv/keystore-pass.txt)
$BT/apksigner sign --ks $KS --ks-pass pass:$PASS --key-pass pass:$PASS \
  --out $HOME/workspace/gnpe-monitor-tv/gnpe-monitor-tv.apk $OUT/app-aligned.apk
$BT/apksigner verify --print-certs $HOME/workspace/gnpe-monitor-tv/gnpe-monitor-tv.apk | head -3
$BT/aapt2 dump badging $HOME/workspace/gnpe-monitor-tv/gnpe-monitor-tv.apk | head -8
ls -lh $HOME/workspace/gnpe-monitor-tv/gnpe-monitor-tv.apk
