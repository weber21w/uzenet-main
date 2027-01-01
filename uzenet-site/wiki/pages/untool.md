# UNTool walkthrough: connect your Uzebox to UzeNet

UNTool (`UN_TOOL.UZE`, shown on screen as **UzeNet Tool v1.2**) is the setup program for the ESP8266 Wi-Fi module in your Uzebox. It installs the UzeNet firmware, joins your Wi-Fi, registers the console and proves that the connection works. You do this once. The settings stay on the module, and every UzeNet game uses them.

This page follows a first setup from start to finish, then covers updates, backups and repairs. The screens are from build 2026123004.

> [!NOTE]
> The screenshots come from an emulated Uzebox and a local test server. The network names, addresses, account, codes and QR code are examples. Do not scan or type them.

## What you need

- A Uzebox with an ESP8266 module (ESP-01, ESP-01S, or the ESP-12F on later boards) that has 1, 2 or 4 MiB of flash. 512 KiB modules are not supported.
- 128 KiB of SPI RAM in the Uzebox to register online. The main screen shows what it found, for example **SPI RAM: 128 KiB detected**.
- An SD card, and the Uzebox bootloader to start programs from it.
- A 2.4 GHz Wi-Fi network that uses WPA2, or has no password. 5 GHz networks do not appear in the scan.
- A phone or computer, and a UzeNet account ([create one](https://uzenet.us/register.html)). You can also set up as a guest when the server allows it.

## Before you start

- Download **UN_TOOL.UZE** from [uzenet.us/roms.html](https://uzenet.us/roms.html#uzenet-tool).
- Copy it to the top folder of the SD card and keep the name **UN_TOOL.UZE**. The tool loads parts of itself from that file, so a renamed copy does not work.
- It is the only file you need. The firmware is inside it.
- Start it from the bootloader menu.

### Buttons

Every choice on screen shows a controller button and a keyboard key. **(A)[1]** means press **A** on the controller, or **1** on a keyboard plugged into the Uzebox.

| Controller | Keyboard | Usual job |
| --- | --- | --- |
| A | 1 | Accept, or do the next setup step |
| B | 2 | Back, cancel, or open Tools |
| X | 3 | Shown on screen |
| Y | 4 | Shown on screen |
| Select | 5 | Shown on screen |

Read the line at the bottom of each screen before you press **B**. On the **Register device** screen it starts guest setup, and **Y** cancels.

## Step 1: Check the module

The steps on this page match the **Setup 1/5** to **Setup 5/5** labels on your TV. UNTool looks at the module as soon as it starts. A new module has the maker's own firmware, so you see **UzeNet TLS firmware not detected**.

![Setup 1/5: a module that still has its original firmware](images/untool-01-identify.png)

Press **A** to install the UzeNet firmware.

If you see **Firmware compatible** instead, the module already has UzeNet firmware. Go to [Step 3](#step-3-join-your-wi-fi).

> [!TIP]
> To keep a copy of what is on the module now, press **B**, then choose **Firmware**, then **Save ESP flash to SD**. See [Back up and restore the module](#back-up-and-restore-the-module).

## Step 2: Install the firmware

This step works offline. It needs no Wi-Fi and no account.

![Setup 2/5: ready to install, with nothing erased yet](images/untool-02-ready.png)

- Check that the screen says **Image CRC verified; fits detected flash**. Nothing has been erased at this point.
- Press **A / Erase and install** to go ahead, or **B / Cancel** to leave the module as it was.
- Keep the power on while it works. The bottom line shows the speed and the time left.

> [!WARNING]
> Installing erases the Wi-Fi settings and certificate on the module. If the module already runs UzeNet firmware, use [Update UzeNet FW](#update-the-module-firmware) instead. It keeps both.

Wait for the result.

![Firmware installed and checked](images/untool-03-installed.png)

The line that matters is **SUCCESS: runtime UzeNet firmware verified**. It means that the module restarted and answered with the new firmware. Press **A** to continue to Wi-Fi.

If you see anything else, see [The firmware install failed](#the-firmware-install-failed).

## Step 3: Join your Wi-Fi

![Setup 3/5: choose how to connect](images/untool-04-wifi.png)

- **A / Scan** lists the networks in range. Use this one.
- **X / Manual** lets you type the name of a hidden network.
- **Y / Reconnect saved WiFi** tries the settings already on the module.

### Pick your network

![The list of networks, with one selected](images/untool-05-scan.png)

Move with the arrows and press **A / Auto** on your network. The strongest signal is at the top: **-31** is stronger than **-79**.

- **A / Auto** lets the module use any access point with that name. This is right for nearly everyone.
- **Y / Pin BSSID** ties the module to that one access point.
- **X / Rescan** looks again.

The **SEC** column shows how each network is protected.

| SEC | Meaning |
| --- | --- |
| O | Open, no password |
| W | WEP |
| 1 | WPA |
| 2 | WPA2 |
| M | Another type, such as WPA and WPA2 mixed |

### Type the password

![Typing the Wi-Fi password with the password shown](images/untool-06-password.png)

- Move with the arrows. **A** adds the highlighted character and **B** deletes the last one.
- **Select** switches between lower and upper case. **X** adds a space.
- **Start** shows or hides the password.
- **Y** finishes. On a keyboard, just type and press **Enter**.

UNTool saves the settings and connects straight away. Open networks connect without asking for a password.

![Setup 3/5 complete: the module has an address](images/untool-07-connected.png)

You are connected when the screen shows **Setup 3/5 complete - WiFi connected** and an IPv4 address. Press **Y / Cert setup** to register the console.

> [!TIP]
> If this console was set up before, press **A / Check saved SSL** instead. It tests the certificate you already have.

## Step 4: Register the console

![Setup 4/5: choose how to register](images/untool-08-register.png)

- **A / Phone / PC** links the console to your UzeNet account. Use this one if you have an account.
- **B / GUEST (LIMITED ACCESS)** sets up without an account. The server can refuse guests or limit how many it accepts, and it shows the reason on screen.
- **X / Account tools** lets you log in or sign up on the Uzebox itself.
- **Select / Import SSL.CRT from SD** is for people who already have a certificate file. See [Import a device identity](SSL_SD_IMPORT.md).

After **A** or **B**, UNTool shows the server, normally **uzenet.us**, and then the UzeNet agreement. Press **A** on each to continue.

### Approve it from your phone or computer

![The pairing screen with an example QR code and TV code](images/untool-09-pairing-code.png)

1. Scan the QR code on your TV, or open [uzenet.us/pair.html](https://uzenet.us/pair.html) and type the 8-character code.
2. Sign in to your UzeNet account.
3. Check that the code on the page matches the code on your TV.
4. Tick **This code matches my TV, and I want to add this console to my account**.
5. Press **Approve console**.

The page says **Approved**, and the TV carries on by itself. The code lasts 10 minutes. If it runs out, press **A / Try again** for a new one.

> [!IMPORTANT]
> Only approve a code that you can see on your own TV. Approving a code adds that console to your account.

## Step 5: Check the link

UNTool installs the certificate and tests the saved connection. There is nothing to press.

![Setup complete for an account](images/untool-10-complete.png)

You are done when you see **Setup 5/5 verified - SETUP COMPLETE!** Press **A** to continue. You can now start any UzeNet game.

If you set up as a guest, this screen also shows a recovery code. Write down the account name and the code before you press **A**. You need both to get the account back at [uzenet.us/recover.html](https://uzenet.us/recover.html).

![Setup complete for a guest, with an example recovery code](images/untool-11-guest-complete.png)

## The main screen

UNTool opens here from now on. It checks the firmware, the Wi-Fi and the saved link, then offers the next step.

![The main screen when everything works](images/untool-12-main-verified.png)

When everything works, the third line says **UzeNet link: active - server responding**. If it does not, the **Setup** line tells you what to do.

| The screen says | Press | What it does |
| --- | --- | --- |
| Setup 3/5: Connect to your 2.4 GHz WiFi | A | Opens Wi-Fi setup |
| Setup 4/5: Set up certificate | A | Registers this console |
| Setup 4/5: Set up certificate | Y | Restores the saved link and keeps your certificate |
| Setup 4/5: Retry saved SSL link | A | Tests the link you already have again |
| Setup 4/5: Retry saved SSL link | Y | Opens certificate setup |
| Setup paused: Restore ESP8266 communication | Y | Tries the module again |
| Setup paused: Restore ESP8266 communication | A | Opens diagnostics |
| Setup 5/5 verified | A | Opens Wi-Fi settings |

> [!TIP]
> If you registered this console before and the screen offers **Set up certificate**, press **Y / Restore saved link** first. It does not create another account or guest.

![Wi-Fi works, but no UzeNet link is saved](images/untool-13-main-no-link.png)

**B** always opens Tools from this screen, and **X** checks for a newer UNTool.

## Keep it up to date

There are two separate updates: the tool on your SD card and the firmware on the module.

### Update the tool

On the main screen, press **X / Check for tool update**. It needs Wi-Fi, but not an account. UNTool shows the server's build number, and **A** downloads it over the copy on your SD card. It checks the download before it replaces anything.

You can also copy a new **UN_TOOL.UZE** onto the card yourself.

### Update the module firmware

When a new UNTool contains newer firmware, it offers **UzeNet firmware update available** when it starts. Press **A / Update now**. You can also do it from Tools: choose **Firmware**, then **Update UzeNet FW**.

![Update the firmware and keep your setup](images/untool-21-update-firmware.png)

It takes about 2 minutes, works offline, and keeps your Wi-Fi settings and certificate.

> [!WARNING]
> **Install Uzenet FW** is a different option in the same menu. It erases your Wi-Fi settings and certificate, and you then repeat Steps 3 to 5.

## Back up and restore the module

A backup is a full copy of the module: firmware, Wi-Fi settings and certificate. It takes 1 to 7 minutes.

- To save one, open **Tools**, then **Firmware**, then **Save ESP flash to SD**. It creates **ESPBK001.BIN**, and later backups use the next number.
- To write one back, choose **Restore ESP flash/SD** in the same menu. It uses the newest backup on the card. To use an older one, rename or remove the newer files first.

![A finished backup](images/untool-22-backup-done.png)

> [!WARNING]
> The backup file contains your Wi-Fi password and the private key for this console. Keep it private, and never attach it to a forum post or bug report.

![Restore replaces everything on the module](images/untool-23-restore.png)

Only restore a backup that was made from the same module.

To put the maker's original firmware back, choose **Restore Espressif FW**. It erases the whole module, and UzeNet games stop working until you install the UzeNet firmware again.

## Tools menu

Press **B** on the main screen. Tools opens a list of five groups. Pick a group with **A**, then an item with **A**. **B** goes back one level.

![The Tools menu](images/untool-14-tools.png)

### WiFi

![The WiFi menu](images/untool-15-menu-wifi.png)

| Item | What it does |
| --- | --- |
| WiFi setup | Scans, connects and saves. This is the one from Step 3. |
| Edit SSID, Edit password, Edit/Clear BSSID | Change one setting by hand |
| Apply settings | Saves the edits. They have no effect until you choose this. |
| Ping Target | Tests the internet connection. The default address is 1.1.1.1. |

### Firmware

![The Firmware menu](images/untool-16-menu-firmware.png)

| Item | What it does | Erases your setup? |
| --- | --- | --- |
| Update UzeNet FW | Updates the module firmware | No |
| Install Uzenet FW | Installs from scratch, as in Step 2 | **Yes** |
| Validate firmware | Checks the firmware inside UN_TOOL.UZE | No |
| Update UzeNet Tool v1.2 | Updates UN_TOOL.UZE on the SD card | No |
| Upgrade Bootloader | Opens the built-in BootJacker, which updates the Uzebox bootloader | No |
| BL6 privacy / shell | Shows or hides you as online, and picks what Bootloader 6 starts | No |
| Save ESP flash to SD | Makes a backup | No |
| Restore ESP flash/SD | Writes a backup to the module | **Replaces it** |
| Restore Espressif FW | Puts the maker's firmware back | **Yes** |

### Account / SSL

![The Account / SSL menu](images/untool-17-menu-account.png)

| Item | What it does |
| --- | --- |
| Account / register | Opens the register screen from Step 4 |
| Use invite code | Registers with an invitation |
| Preferred server | Changes the server. Leave it at uzenet.us unless you run your own. |
| Repair saved SSL | Saves the link settings again and keeps your certificate |
| Import SSL.CRT from SD | Installs a certificate file. See [Import a device identity](SSL_SD_IMPORT.md). |

### Console / HW

![The Console / HW menu](images/untool-18-menu-console.png)

| Item | What it does |
| --- | --- |
| Raw UART console | Sends commands straight to the module |
| Probe AT Baud | Finds the speed that the module is using |
| Boot Flash Mode, Boot Normal | Restart the module in its loader, or normally |
| Test SPI RAM | Finds the size and tests samples of it. It puts the contents back. |
| Display calibration | Moves the picture if your TV cuts off the edge |
| Timezone / clock | Sets the time zone. The default is UTC. |
| LAN Debug (:6060) | Lets a computer on your network see this screen and press buttons. Leave it off unless you need it. |

### Status / Diag

![The Status / Diag menu](images/untool-19-menu-status.png)

| Item | What it does |
| --- | --- |
| Device summary | Shows the last check in one screen |
| Config Status | Shows edits that are not applied yet |
| ROM Info | Reads the chip and its flash size |
| Startup diagnostics | Shows a log of the start-up checks. **X** saves it to the SD card. |
| Request Remote Help | Shares read-only diagnostics with a helper until you end it |

## If something goes wrong

### My network is not in the list

- Check that the router has 2.4 GHz turned on. The module cannot see 5 GHz.
- Press **X / Rescan**, and use the arrows to look at the other pages.
- For a hidden network, go back and choose **X / Manual**.

### Wi-Fi does not connect

The screen shows **E09** and the step that failed. The **Join** number gives the reason.

| Join | Reason | Try this |
| --- | --- | --- |
| 1 | Timed out | Move closer to the router and try again |
| 2 | Wrong password | Type it again, and press **Start** to see it |
| 3 | Network not found | Check the name and that 2.4 GHz is on |
| 4 | Connection failed | Check that the router uses WPA2 |

### It says Server unavailable during registration

The module could not reach the registration server. Check that your internet connection works, wait a minute, and press **A / Try again**. If it keeps failing, the network may be blocking UzeNet. It uses TCP ports 34567, 34568 and 34569.

### The link was working and now it is not

1. On the main screen, press **A / Retry saved SSL link** if it is offered.
2. If the screen says that no link is saved, press **Y / Restore saved link**.
3. If that does not help, open **Tools**, **Account / SSL**, **Repair saved SSL** and press **A**.

![Repair keeps the installed certificate](images/untool-20-repair.png)

None of these creates a new account. Register again only if they all fail.

### The firmware install failed

- If the screen says **NO FLASH CHANGES**, the module is as it was. Check that the module is seated properly and try again.
- If it failed later, the firmware on the module is incomplete. Run the install again. UNTool installs through a loader that is built into the chip, so a failed install cannot remove it.
- Press **X / ROM details** for the technical reason. A photo of both screens is the best thing to post when you ask for help.

### The edge of the picture is cut off

Open **Tools**, **Console / HW**, **Display calibration**. Press **Left** or **Right** until you can read both edges, then **A** to save.

![Display calibration](images/untool-25-display.png)

### Get help

Open **Tools**, **Status / Diag**, **Startup diagnostics** and press **X / Save to SD**. This writes **UN_DIAG.TXT** to the card. The log leaves out Wi-Fi passwords and certificate keys.

![Startup diagnostics](images/untool-24-diagnostics.png)

Post the file on the [Uzebox forums](https://uzebox.org/forums/) with a photo of the screen that shows the problem. For the meaning of each message, see [Troubleshooting](TROUBLESHOOTING.md).
