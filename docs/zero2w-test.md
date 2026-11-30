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

## 1. Система

1. С **Raspberry Pi Imager** запишете **Raspberry Pi OS Lite (64-bit)** на картата. Версия Bookworm е с Qt 6.4, точно като тази, на която е проверено приложението.
2. В настройките на Imager задайте потребител и парола, Wi-Fi и **SSH**. Така ще работите от компютъра по мрежата.
3. Пуснете Zero 2 W и влезте по SSH: `ssh ПОТРЕБИТЕЛ@ИМЕ.local`

## 2. Пакети

```sh
sudo apt update
sudo apt install -y git cmake g++ qt6-base-dev qt6-declarative-dev \
    qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtqml-workerscript \
    fonts-inter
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

**Свързване на телефон:** на екрана „Телефон“ **задръжте OK** (Enter на клавиатурата). Системата става видима за 2 минути. На телефона потърсете Bluetooth устройства и изберете Zero 2 W (името му е името на хоста от Imager). На екрана излиза 6-цифрен код, който трябва да съвпада с кода на телефона. На телефона разрешете достъп до контактите и съобщенията. Следващия път телефонът се свързва сам.

> Тази част е проверена само с фалшиви BlueZ, oFono и obexd (`app/tests/run_bluetooth_test.sh`), не с истински телефон. Настройките на PipeWire и oFono се различават между версиите. Ако нещо не тръгне, пратете ми съобщенията от `journalctl --user -u rt3ui` и `journalctl -u ofono`.

## 9. Автоматично стартиране

Приложението се пуска като **потребителска услуга**: така има достъп до PipeWire и obexd, които работят в сесията на потребителя.

```sh
mkdir -p ~/.config/systemd/user
cp app/deploy/rt3ui.service ~/.config/systemd/user/
systemctl --user daemon-reload
systemctl --user enable --now rt3ui
sudo loginctl enable-linger $USER
```

Последната команда кара потребителските услуги да тръгват при включване, без да влизате в системата.

Спиране: `systemctl --user stop rt3ui`. Изключване на автоматичното стартиране: `systemctl --user disable rt3ui`. Съобщенията на приложението: `journalctl --user -u rt3ui -f`.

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
