# Безжичен Android Auto

Телефонът се свързва без кабел, като при готовите безжични устройства:

1. **Bluetooth.** Телефонът е сдвоен със системата. Щом се свърже, отваря услугата на Android Auto (UUID `4de17a00-52cb-11e6-bdf4-0002a5d5c51b`, RFCOMM канал 8).
2. **Обмен по Bluetooth.** Системата казва на телефона адреса си и порта (10.0.0.1:5288). Телефонът пита за Wi-Fi мрежата и получава името, паролата и MAC адреса ѝ.
3. **Wi-Fi.** Телефонът влиза в мрежата на системата. Raspberry Pi е точка за достъп, а не клиент.
4. **Android Auto.** Телефонът се свързва по TCP към 10.0.0.1:5288 и започва протоколът на Android Auto: картина (H.264), звук, микрофон, управление.

## Докъде е стигнато

| Част | Състояние |
|---|---|
| Услугата по Bluetooth и обменът (стъпки 1–2) | **готови**, `app/src/aa/`; тествани с фалшив BlueZ и фалшив телефон |
| Wi-Fi мрежата на Raspberry Pi (стъпка 3) | описана по-долу |
| Самият Android Auto (стъпка 4) | **готов**, `app/src/aa/projection/` с библиотеката aasdk; тестван с фалшив телефон, който говори протокола на Android Auto |

Какво прави сесията:

- **картина:** H.264 от телефона, декодирана с GStreamer. На Raspberry Pi се ползва хардуерният декодер (`v4l2h264dec`), иначе софтуерен. Телефонът рисува 800×480, но оставя по 40 px празни горе и долу, така че Android Auto се побира точно между лентите на екрана NAV;
- **звук:** музика (48 kHz стерео), навигация и системни звуци (16 kHz). Отиват към звуковата система по подразбиране, тоест през CamillaDSP;
- **микрофон:** микрофонът на колата за „Ok Google“;
- **управление без сензорен екран:** копчето в средата е въртящият се контролер на Android Auto. Стрелките и OK са кръстачка, ESC е „назад“, задържаният OK пуска Google Assistant, ◄◄ ►► сменят песента. MENU, TEL, VOL и останалите бутони си вършат обичайната работа;
- **данни към телефона:** нощен режим (със светлините на колата или от бутона DARK) и „движение без ограничения“;
- **край:** когато телефонът прекъсне или се изключи, екранът се връща на „очаква телефона“.

Съобщенията по Bluetooth са кодирани ръчно по описанията в aasdk (`aap_protobuf/aaw/*.proto`). Байтовете са сверени с `protoc` в тестовете.

**Как е проверено** (`app/tests/run_aa_session_test.sh`): фалшив телефон минава по TCP целия протокол. Обменят се версии и TLS 1.2, телефонът получава описанието на системата и отваря каналите. После праща 3 секунди H.264 видео и звук, а тестът натиска бутоните на RT3. Проверява се:
- какво пристига в телефона: копчето, стрелките, OK, задържан OK, ESC и нощният режим при включени светлини;
- че картината се показва на екрана;
- че след „довиждане“ екранът се връща в изходно положение.

С истински телефон още не е пробвано.

Екранът NAV показва докъде е стигнала връзката: очаква телефона, телефонът отваря Android Auto, влиза в Wi-Fi, свързан е, после самата картина. При грешка показва причината, например „грешна парола на Wi-Fi мрежата“. Началният екран показва същото накратко.

## Wi-Fi мрежа на Raspberry Pi

Raspberry Pi OS Bookworm ползва NetworkManager. Мрежата се прави с една команда. `ipv4.method shared` пуска и раздаването на адреси (DHCP) на телефона:

```sh
sudo nmcli con add type wifi ifname wlan0 con-name aa-hotspot autoconnect yes \
    ssid C5-AndroidAuto mode ap 802-11-wireless.band bg \
    ipv4.method shared ipv4.addresses 10.0.0.1/24 \
    wifi-sec.key-mgmt wpa-psk wifi-sec.psk 'ВАШАТА-ПАРОЛА'
sudo nmcli con up aa-hotspot
```

**Внимание:** след това Pi вече не е в домашната Wi-Fi мрежа. За SSH свържете компютъра към `C5-AndroidAuto` и влезте с `ssh ПОТРЕБИТЕЛ@10.0.0.1`. Връщане към домашната мрежа: `sudo nmcli con down aa-hotspot`.

**Zero 2 W има само 2,4 GHz.** Някои телефони искат 5 GHz за безжичен Android Auto. Тогава екранът казва „телефонът не поддържа канала на мрежата (може да иска 5 GHz)“. CM4 има и 5 GHz: там вместо `band bg` се пише `802-11-wireless.band a 802-11-wireless.channel 36`.

## Пускане

```sh
./build/rt3ui --android-auto --aa-password 'ВАШАТА-ПАРОЛА'
```

| Опция | По подразбиране | |
|---|---|---|
| `--aa-ssid` | `C5-AndroidAuto` | името на Wi-Fi мрежата, същото като в `nmcli` |
| `--aa-password` | — | паролата ѝ |
| `--aa-ip` | `10.0.0.1` | адресът на Pi в нея |
| `--aa-wifi` | `wlan0` | Wi-Fi интерфейсът; MAC адресът му се казва на телефона |
| `--aa-port` | `5288` | портът, към който се свързва телефонът |

За автоматично пускане опциите отиват в `~/.config/rt3ui.env` (вижте `zero2w-test.md`).

Първия път телефонът се сдвоява от екрана „Телефон“ (задържане на OK). В Android Auto на телефона трябва да е включен „Безжичен Android Auto“.

## Сглобяване с aasdk

[aasdk](https://github.com/opencardev/aasdk) е библиотека с отворен код (GPLv3), която изпълнява протокола на Android Auto откъм колата. Приложението се сглобява и без нея, но тогава стига само до „свързан по Wi-Fi“. CMake казва кое е: `Android Auto projection: on` или `off`.

На Raspberry Pi (на Zero 2 W сглобяването на aasdk отнема около час и иска swap от 1 GB, вижте `zero2w-test.md`):

```sh
sudo apt install -y libboost-system-dev libboost-log-dev libusb-1.0-0-dev libssl-dev \
    libprotobuf-dev protobuf-compiler libabsl-dev \
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-good gstreamer1.0-libav
git clone https://github.com/opencardev/aasdk.git
cmake -S aasdk -B aasdk/build -DCMAKE_BUILD_TYPE=Release -DSKIP_BUILD_PROTOBUF=ON -DSKIP_BUILD_ABSL=ON
cmake --build aasdk/build -j1
sudo cmake --install aasdk/build && sudo ldconfig
# после наново приложението:
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2
```

Програмата, която ползва aasdk, също попада под GPLv3. За частно ползване в собствената кола това не е проблем.
