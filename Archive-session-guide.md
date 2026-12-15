# Keeping Archive.org signed in on PS4

## Try the built-in option first

1. Open Settings → Archive.org. Select Sign in, choose Email and password and enter your details. R2 advances and submits. R1 toggles password visibility.
2. Wait for “Signed in. PS4 save verified.” Close the app completely, reopen under the same PS4 user and check Settings → Archive.org.
3. If the save cannot be verified, highlight Archive.org and press Square, then X to confirm local storage. Circle keeps the session in memory only. Wait for “Local session saved and verified.” Repeat the reopen check. Only use this fallback on a private console. The session file is unencrypted and anyone who can read it could use your account.

Overdrive saves two login cookies. It does not need to save your password. Archive.org can expire or revoke a session. PS4 background downloads do not use this sign-in. Public downloads can work even when signed out.

## Optional manual session transfer

Select Settings → Archive.org → Sign in → Manual session file. Choose your browser. Left and Right change pages. Circle returns to the browser list. This method creates a shared file that other PS4 profiles may use. Skip it on a shared console.

1. If already signed in to Overdrive, press X on Archive.org and confirm sign-out before uploading. Quit Overdrive.
2. Sign in to your own account at https://archive.org/ in a private location. With the page open, use the instructions for your browser.

   - **Chrome or Chromium** — Right-click the page and choose Inspect. Select Application in the toolbar or its overflow menu. In Storage, expand Cookies and select the Archive.org origin. [Chrome DevTools guide](https://developer.chrome.com/docs/devtools/application/cookies)
   - **Safari** — If Develop is hidden, enable features for web developers under Safari → Settings → Advanced. Choose Develop → Show Web Inspector. Select Storage → Cookies → archive.org. [WebKit Storage guide](https://webkit.org/web-inspector/storage-tab/)
   - **Firefox** — Right-click the page and choose Inspect. Open the Storage tab using the overflow menu if necessary. Expand Cookies and select the Archive.org origin. [Firefox Storage Inspector](https://firefox-source-docs.mozilla.org/devtools-user/storage_inspector/index.html)

   Locate the rows named `logged-in-user` and `logged-in-sig`. Use the Value column. If either is missing, use the built-in sign-in method instead.

3. Open Notepad or use Format → Make Plain Text in TextEdit. Create one line using the following format, replacing USER and SIG with the exact respective cookie values. Preserve percent encoding. Do not include quotes, other cookies, or your password.

       logged-in-user=USER; logged-in-sig=SIG

4. Save as UTF-8 plain text named `archive-session.txt` in a private local folder outside cloud sync. Check that the name does not end in .txt.txt. Treat this file as a password. Never send it or a screenshot of the values to anyone.
5. Start your PS4 file transfer server on a private network. In a client such as FileZilla, open Site Manager and enter the PS4 address, protocol, port and authentication shown by the server. Use encrypted FTPS or SFTP if supported. Plain FTP exposes the session in transit. If only plain FTP is available, use the built-in save option above or an isolated direct connection between your Mac and PS4. Do not expose the server to the internet.
6. Navigate to `/data/overdrive-ps4/` on the PS4 and upload the file. Confirm the full remote path is `/data/overdrive-ps4/archive-session.txt`. Disconnect and stop the server. Delete the Mac copy, empty it from Trash and clear any clipboard history containing the values.
7. Reopen Overdrive and check Settings → Archive.org for “Session file loaded.” This confirms the file was read, but the service can still reject expired cookies. If it fails, check the path, file extension, plain-text format and cookie names.

To remove the session, press X on the signed-in Archive.org row and confirm with X. This also removes a detected shared session file. Check the result before leaving the console.
