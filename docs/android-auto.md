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
| Приемане на телефона по TCP (стъпка 4) | **готово**: екранът показва „свързан по Wi-Fi“ |
| Самият Android Auto: картина, звук, управление | **предстои**; трябва библиотеката **aasdk** |

Съобщенията по Bluetooth са кодирани ръчно по описанията в aasdk (`aap_protobuf/aaw/*.proto`). Байтовете са сверени с `protoc` в тестовете.

Екранът NAV показва докъде е стигнала връзката: очаква телефона, телефонът отваря Android Auto, влиза в Wi-Fi, свързан е. При грешка показва причината, например „грешна парола на Wi-Fi мрежата“. Началният екран показва същото накратко.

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

## Следващата стъпка: aasdk

[aasdk](https://github.com/opencardev/aasdk) е библиотека с отворен код (GPLv3), която изпълнява протокола на Android Auto откъм колата. С нея ще дойдат:

- картината от телефона: H.264 видео, декодирано с хардуера на Pi и показано в екрана NAV;
- звукът: музика, навигация и гласов асистент през CamillaDSP;
- микрофонът за гласовите команди;
- управлението: копчето и стрелките на RT3 като въртящ се контролер (Android Auto го поддържа, затова не трябва сензорен екран);
- данни към телефона: нощен режим от светлините, движение, скорост.

**В тази среда сглобяването на aasdk е спряно от защитата на средата**, затова ще стане на Raspberry Pi или след разрешение. На Pi:

```sh
sudo apt install -y libboost-system-dev libboost-log-dev libusb-1.0-0-dev libssl-dev \
    libprotobuf-dev protobuf-compiler libabsl-dev
git clone https://github.com/opencardev/aasdk.git
cmake -S aasdk -B aasdk/build -DCMAKE_BUILD_TYPE=Release -DSKIP_BUILD_PROTOBUF=ON -DSKIP_BUILD_ABSL=ON
cmake --build aasdk/build -j2
```

Програмата, която ползва aasdk, също попада под GPLv3. За частно ползване в собствената кола това не е проблем.
