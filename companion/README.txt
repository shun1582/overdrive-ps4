Overdrive Companion for Overdrive Store PS4 0.9.23

Use your own computer and PS4 on a trusted home network. No Payloader Server, port forwarding or FTP is needed.

Mac with Python 3
Open Start Companion.command. The first launch creates an isolated Python environment in Application Support and installs PyNaCl from PyPI. Open the launcher before requesting a code.

Other computers with Python 3
In this folder, run python -m pip install PyNaCl==1.6.2 and then python companion.py in a virtual environment.

1. In Overdrive, open Settings > Archive.org > Companion device.
2. In the local browser page enter the PS4 address including :9842 and the four groups of the code. The page is on 127.0.0.1 on your computer. The PS4 address is a destination, not a website.
3. Enter your own Archive.org email and password and click Send to PS4. The local helper encrypts them for the console, which submits them to Archive.org using the existing login flow.
4. Confirm the result on your TV. The browser confirms sending only. If nothing arrives, check local network permissions, Wi-Fi client isolation and the code. Restart the helper for another attempt.

The PS4 listens on UDP 9842 only while pairing, for up to 3 minutes. Circle cancels. The browser helper ends after sending or 5 minutes. Keep the code private. Do not save your password in the browser on shared machines. Sign out in Settings to remove a saved session.
