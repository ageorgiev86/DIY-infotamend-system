# Тест на Raspberry Pi Zero 2 W

Временна тестова платка, докато дойде CM4. Пуска същото приложение `rt3ui` на 7" HDMI екран, а USB клавиатура замества бутоните на RT3.

> Ръководството още не е минато на истински Zero 2 W. Ако някоя стъпка не работи, запишете точното съобщение за грешка.

## Какво трябва

- Raspberry Pi Zero 2 W
- карта microSD, поне 16 GB
- захранване 5 V / 2,5 A с micro-USB
- 7" HDMI екран (800×480 или 1024×600) и кабел или адаптер **mini-HDMI**
- USB клавиатура и **OTG адаптер** micro-USB → USB-A. Портът за данни е средният, с надпис USB, а не PWR
- по желание USB хъб, ако ще връзвате още нещо

## Бърза инсталация

Всички стъпки по-долу ги прави един скрипт. Може да се пуска многократно без вреда:

```sh
git clone https://github.com/ageorgiev86/diy-infotamend-system.git
cd diy-infotamend-system
bash app/deploy/install.sh            # всичко освен Android Auto
bash app/deploy/install.sh --aasdk    # + картината на Android Auto (около час)
bash app/deploy/install.sh --hotspot ПАРОЛА   # + Wi-Fi мрежата за безжичния Android Auto
bash app/deploy/install.sh --splash картинка.jpg   # + картина при зареждане, анимирана
bash app/deploy/install.sh --update   # обновяване: git pull, сглобяване, рестарт
bash app/deploy/report.sh             # при проблем: събира всичко за мен в един файл
```

**Картината при зареждане** (`--splash`): от включването до готовата система на екрана стои твоята картина (лого на черен фон, JPG или PNG), без текст и без малиновото лого. Скриптът `app/tools/splash_prep.py` я разделя по яркост на части и я анимира:
- линиите, които я пресичат, изплуват и се плъзват от двете страни;
- частите на логото (всеки шеврон поотделно, отдолу нагоре) изплуват, като леко се издигат;
- надписът идва последен;
- после през логото на всеки 3,5 секунди минава отблясък.

Анимацията я пуска зареждането на Linux (Plymouth). Програмата поема готовата картина на същото място и плавно я скрива. Когато запалването се включи отново, преди системата да е изгаснала, програмата пуска анимацията отначало. Картината запълва екрана; ако формата е различна, отрязва се малко от краищата. Смяна: пусни отново със същата опция и нова картина. Преглед на компютъра: `python3 app/tools/splash_prep.py картинка.jpg папка --preview преглед.gif`.

Тестовете по ред са в [`test-plan.md`](test-plan.md). Стъпките по-долу обясняват какво прави скриптът и как се прави на ръка.

## 1. Система

1. С **Raspberry Pi Imager** запишете **Raspberry Pi OS Lite (64-bit)** на картата. Версия Bookworm е с Qt 6.4, точно като тази, на която е проверено приложението.
2. В настройките на Imager задайте потребител и парола, Wi-Fi и **SSH**. Така ще работите от компютъра по мрежата.
3. Пуснете Zero 2 W и влезте по SSH: `ssh ПОТРЕБИТЕЛ@ИМЕ.local`

## 2. Пакети

```sh
sudo apt update
sudo apt install -y git cmake g++ qt6-base-dev qt6-declarative-dev \
    qt6-multimedia-dev qt6-websockets-dev qt6-serialport-dev \
    qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtqml-workerscript \
    qml6-module-qtmultimedia gstreamer1.0-plugins-good fonts-inter espeak-ng
```

## 3. Повече swap за сглобяването

Zero 2 W има само 512 MB памет. Сглобяването може да спре без повече swap:

```sh
sudo sed -i 's/^CONF_SWAPSIZE=.*/CONF_SWAPSIZE=1024/' /etc/dphys-swapfile
sudo systemctl restart dphys-swapfile
```

## 4. Кодът и сглобяването

Хранилището е частно, затова клонирайте с вашия GitHub акаунт (по SSH ключ или с личен токен):

```sh
cd ~
git clone https://github.com/ageorgiev86/DIY-infotamend-system.git diy-infotamend-system
cd diy-infotamend-system
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
```

`-j2` е нарочно: с повече паралелни задачи паметта може да не стигне.

## 5. Пускане на екрана

Без работен плот, директно през графичния чип:

```sh
QT_QPA_PLATFORM=eglfs ./build/rt3ui --fullscreen
```

Спира се с **Ctrl+C** от SSH.

**Ако eglfs не тръгне,** има резервен вариант без графичния чип. Той е по-бавен, но показва дали проблемът е в графиката:

```sh
QT_QPA_PLATFORM=linuxfb QT_QUICK_BACKEND=software ./build/rt3ui --fullscreen
```

**Без екран, през мрежата:** Qt може да покаже приложението през VNC. Отваря се с VNC програма на компютъра на адрес `ИМЕ.local:5900`:

```sh
QT_QPA_PLATFORM=vnc QT_QUICK_BACKEND=software ./build/rt3ui
```

## 6. Ако екранът не показва правилна резолюция

Някои 7" HDMI екрани не съобщават резолюцията си правилно. Добавете в края на реда в `/boot/firmware/cmdline.txt` (на същия ред, с интервал):

```
video=HDMI-A-1:800x480@60
```

За 1024×600 заменете с `1024x600@60`. След това рестартирайте.

### Екран Full HD (7" 1920×1080)

Интерфейсът е подреден за 800×480. На по-ситен екран се увеличава равномерно с `QT_SCALE_FACTOR`, колкото пъти е по-висок екранът от 480 реда:

| Екран | `QT_SCALE_FACTOR` |
|---|---|
| 800×480 | не се задава |
| 1024×600 | 1.25 |
| 1280×720 | 1.5 |
| 1920×1080 | 2.25 |
| 1920×1200 | 2.4 |

```sh
QT_SCALE_FACTOR=2.25 QT_QPA_PLATFORM=eglfs ./build/rt3ui --fullscreen
```

За автоматичното пускане се добавя ред `QT_SCALE_FACTOR=2.25` в `~/.config/rt3ui.env`. Подредбата се разтяга по ширина, затова 16:9 също става. Android Auto сам иска от телефона картина по размера на екрана (800×480, 1280×720 или 1920×1080).

На Zero 2 W Full HD натоварва повече графиката. CM4 се справя без проблем.

## 7. Управление

Клавиатурата замества бутоните на RT3: стрелки, Enter (OK), Q/E (копчето), Esc, M, N, A, T, I, K и т.н. Пълният списък и клавишите за симулация на колата (R задна скорост, F1–F10 климатик и парктроник) са в [`app/README.md`](../app/README.md).

## 8. Bluetooth: телефон, SMS, музика

Приложението ползва стандартните части на Linux за Bluetooth:

| Част | За какво |
|---|---|
| **BlueZ** | Bluetooth, свързаният телефон, батерията му, сдвояване, управление на музиката |
| **oFono** | обаждания (хендсфри профил) |
| **obexd** | контакти, история на обажданията и SMS |
| **PipeWire** | самият звук на музиката и разговорите |
| **espeak-ng** | четене на съобщенията на глас (има български глас) |

**Пакети:**

```sh
sudo apt install -y bluez bluez-obexd ofono pipewire pipewire-audio wireplumber \
    libspa-0.2-bluetooth espeak-ng
```

**Разговорите през oFono.** PipeWire трябва да остави хендсфри профила на oFono. В Bookworm (WirePlumber 0.4) създайте `/etc/wireplumber/bluetooth.lua.d/60-rt3ui.lua`:

```lua
bluez_monitor.properties["bluez5.hfphsp-backend"] = "ofono"
```

**Права.** Потребителят трябва да е в групата `bluetooth`, а oFono по подразбиране допуска само root. Затова се добавя правило за вашия потребител:

```sh
sudo usermod -aG bluetooth $USER
sed "s/USERNAME/$USER/" app/deploy/rt3ui-ofono.conf | sudo tee /etc/dbus-1/system.d/rt3ui-ofono.conf
sudo systemctl reload dbus
sudo systemctl enable --now ofono
```

След това рестартирайте.

**Свързване на телефон:** докато няма сдвоен телефон, системата е видима сама. За още телефони: на екрана „Телефон“ **задръжте OK** (Enter на клавиатурата), системата става видима за 2 минути. На телефона потърсете Bluetooth устройства и изберете Zero 2 W (името му е името на хоста от Imager). Телефонът само пита дали да се сдвои, без код за сравняване. На телефона разрешете достъп до контактите и съобщенията. Следващия път телефонът се свързва сам.

> Тази част е проверена само с фалшиви BlueZ, oFono и obexd (`app/tests/run_bluetooth_test.sh`), не с истински телефон. Настройките на PipeWire и oFono се различават между версиите. Ако нещо не тръгне, пратете ми съобщенията от `journalctl --user -u rt3ui` и `journalctl -u ofono`.

## 9. Сигналите задна скорост и светлини, и камерата

**На масата** сигналите се симулират с два бутона (или ключа). Всеки се връзва между пин и маса (GND). Резистор не трябва, защото приложението включва вградения резистор към плюса.

| Сигнал | Пин (BCM) | Извод на гребена |
|---|---|---|
| задна скорост | GPIO 17 | 11 |
| светлини | GPIO 27 | 13 |
| маса | GND | 9 или 14 |

Пуска се с опциите:

```sh
QT_QPA_PLATFORM=eglfs ./build/rt3ui --fullscreen --gpio-reverse 17 --gpio-lights 27
```

Натиснат бутон = сигналът е включен. Задната скорост показва камерата и парктроника. Светлините затъмняват екрана, когато в „Настройки › Дисплей“ яркостта е „Авто“.

**В колата** 12 V не се връзват директно към пина: той издържа само 3,3 V. Между тях се слага **оптрон** (например PC817), който пази Raspberry Pi и от пиковете в колата:

```
+12 V сигнал ──[ 2,2 kΩ ]──► анод (1)    колектор (4) ── GPIO пин
маса на колата ─────────────  катод (2)  емитер (3)   ── GND на Raspberry Pi
```

Когато има 12 V, оптронът дърпа пина към маса, точно като бутона на масата.

**Камера.** Поддържа се всяка камера, която Linux вижда като видео устройство (`/dev/video0`):
- USB камера
- обикновената аналогова камера за задно виждане през **USB видео грабер**

Пакетите:

```sh
sudo apt install -y qml6-module-qtmultimedia gstreamer1.0-plugins-good
```

Ако има няколко камери, `--camera ИМЕ` избира по част от името. Ако образът е обърнат наляво-надясно, `--camera-mirror` го оправя. Камерата се включва само докато е на екрана.

> Не съм проверил с истински пинове и камера. Тук няма такъв хардуер. Ако не тръгнат, пратете ми какво пише при стартиране за `gpio` и съобщението на екрана на камерата.

## 10. Звукова обработка (CamillaDSP)

Еквалайзерът, балансът, loudness и силата на звука от екрана „Звук“ управляват **CamillaDSP**. Пътят на звука:

```
приложения → PipeWire → виртуална звукова карта (ALSA loopback) → CamillaDSP → HDMI / DAC
```

1. **Виртуалната звукова карта**, зарежда се при всяко включване:

   ```sh
   echo snd-aloop | sudo tee /etc/modules-load.d/snd-aloop.conf
   sudo modprobe snd-aloop
   ```

2. **CamillaDSP:** изтеглете версията за `aarch64` (Linux, 64-bit ARM) от страницата с издания на проекта в GitHub (HEnquist/camilladsp) и я разархивирайте в `~/camilladsp/`.

3. **Конфигурация и услуга:**

   ```sh
   mkdir -p ~/.config/camilladsp ~/.config/systemd/user
   cp app/deploy/camilladsp.yml ~/.config/camilladsp/
   cp app/deploy/camilladsp.service ~/.config/systemd/user/
   ```

   В `~/.config/camilladsp/camilladsp.yml` сменете `playback.device` според изхода. Списъкът е с `aplay -L`. Примерите са в самия файл: HDMI, I²S DAC, USB звукова карта.

   ```sh
   systemctl --user daemon-reload
   systemctl --user enable --now camilladsp
   ```

4. **PipeWire да праща звука към виртуалната карта:** намерете я в `wpctl status` (обикновено „Loopback Analog Stereo“) и я направете изход по подразбиране с `wpctl set-default НОМЕР`.

На екрана „Звук“ горе вдясно пише дали CamillaDSP е свързан и колко изхода има. Ако пише „CamillaDSP не работи“, вижте `journalctl --user -u camilladsp`.

> Проверено е с тестове и с фалшив CamillaDSP, който проверява конфигурацията по правилата на версия 4. С истинския CamillaDSP още не е пускано.

## 11. FM радио (модул TEF6686)

Включете I²C: `sudo raspi-config` › Interface Options › I2C › Да. Свържете модула (SDA към извод 3, SCL към извод 5, GND, захранване според модула) и проверете, че се вижда на адрес `64`:

```sh
sudo apt install -y i2c-tools
i2cdetect -y 1
```

Пачът на NXP се вади с `python3 app/tools/tef_patch.py пач.h ~/.config/rt3ui/`, а приложението се пуска с `--radio tef6686 --radio-patch ~/.config/rt3ui/tef-patch.bin --radio-lut ~/.config/rt3ui/tef-lut.bin`. На Zero 2 W няма кодек, затова за проба изходът на модула отива направо към слушалки или усилвател. Всичко за модула е в [`radio.md`](radio.md).

## 12. Безжичен Android Auto

Wi-Fi мрежата на Pi, сглобяването с aasdk и пускането са описани в [`android-auto.md`](android-auto.md). Без aasdk телефонът стига до „свързан по Wi-Fi“; с нея на екрана NAV се появява Android Auto.

## 13. Автоматично стартиране

Приложението се пуска като **потребителска услуга**: така има достъп до PipeWire и obexd, които работят в сесията на потребителя.

```sh
mkdir -p ~/.config/systemd/user
cp app/deploy/rt3ui.service ~/.config/systemd/user/
systemctl --user daemon-reload
systemctl --user enable --now rt3ui
sudo loginctl enable-linger $USER
```

Последната команда кара потребителските услуги да тръгват при включване, без да влизате в системата.

Опциите (пинове, камера) се пишат във файла `~/.config/rt3ui.env`, например:

```sh
echo 'RT3UI_OPTIONS=--gpio-reverse 17 --gpio-lights 27' > ~/.config/rt3ui.env
systemctl --user restart rt3ui
```

Спиране: `systemctl --user stop rt3ui`. Изключване на автоматичното стартиране: `systemctl --user disable rt3ui`. Съобщенията на приложението: `journalctl --user -u rt3ui -f`.

Например с радиото и клавиатурата:

```sh
echo 'RT3UI_OPTIONS=--gpio-reverse 17 --gpio-lights 27 --keypad /dev/serial0 --radio tef6686 --radio-patch /home/pi/.config/rt3ui/tef-patch.bin --radio-lut /home/pi/.config/rt3ui/tef-lut.bin' > ~/.config/rt3ui.env
```

## Какво да проверим на Zero 2 W

| Проверка | Как |
|---|---|
| Плавност на интерфейса | смяна на екрани, еквалайзер, парктроник |
| Време до готов екран след включване | хронометър от включване на тока до началния екран; `systemd-analyze` показва колко отнема системата |
| Памет | `free -m`, докато приложението работи |
| Натоварване | `top`, докато радиото и музиката „свирят“ и се сменят екрани |

Резултатите ще ни кажат какво трябва да оптимизираме, преди да минем на CM4.

## Какво не може да се провери на Zero 2 W

- 8-те канала на PCM3168A: по-старите Raspberry Pi на практика дават 2 канала звук по I²S
- истинското натоварване с Android Auto и всичко едновременно: CM4 е значително по-мощен
