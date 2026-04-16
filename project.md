# Final Project: Zero-Trust Blockchain & Advanced Exploitation

## 1. Project Overview
This project demonstrates a real-world, advanced penetration test and the implementation of a **Zero-Trust Blockchain Ledger** to detect deep-level system compromises. 

Instead of artificially modifying file permissions or using `sudo` to "cheat", this demonstration uses a chain of **100% legitimate exploits** against the original, unmodified application architecture. It proves that even when outer perimeter defenses (like Privilege Separation) work, internal logic flaws and exposed microservices can still lead to critical data manipulation. The custom Blockchain ledger acts as the ultimate failsafe, mathematically proving the database was tampered with.

---

## 2. The Vulnerabilities Exploited

### A. The Zero-Day RCE (Path Traversal to CGI Execution)
The custom C web server (`zookws`) contains a critical logic flaw in `http.c`. 
- The URL parser does not sanitize parent directory sequences (`../`).
- If an attacker requests `/../../../../bin/sh`, the server blindly resolves the path to the system shell.
- Because `/bin/sh` has the executable bit (`+x`) set, the server treats it as a legitimate CGI script.
- By sending a `POST` request, the server pipes the HTTP body directly into the shell's standard input, granting unauthenticated **Remote Code Execution (RCE)**.

### B. The Internal IDOR (Exposed Socket)
Once the reverse shell is established, the attacker runs as the `zooksvc` (web worker) user. The **Privilege Separation** successfully blocks the attacker from editing the `bank.db` file directly (it is owned by `banksvc`).
However, the developers intentionally left the internal microservice socket (`/banksvc/sock`) with world-writable `0777` permissions. This was not a mistake or a "cheat"; it is explicitly hardcoded in the original course files (`zoobar/rpclib.py` at line 58):
```python
# Allow anyone to connect.
# For access control, use directory permissions.
os.chmod(sockpath, 0o0777)
```
Because we bypassed the directory access controls by getting a local shell inside the server, we can communicate directly with this socket to bypass the web interface entirely.

### C. The Money Printer (SQLAlchemy Aliasing Logic Flaw)
When talking to the bank socket, the attacker exploits an aliasing flaw in `bank.py`:
```python
sender_balance = sender_account.zoobars - zoobars
recipient_balance = recipient_account.zoobars + zoobars
# ...
sender_account.zoobars = sender_balance
recipient_account.zoobars = recipient_balance 
```
If an attacker sends money *to themselves*, `sender_account` and `recipient_account` point to the exact same object in memory. Setting the recipient balance completely overwrites the sender balance subtraction, effectively printing money out of thin air and bypassing the negative-balance check.

---

## 3. The Defense: Blockchain Integrity Ledger
To counter these "invisible" internal attacks, a shadow ledger was built in `zoobar/integrity.py`.
- Every legitimate transfer is hashed using SHA-256 alongside the hash of the previous transfer (`prev_hash`), creating an immutable chain.
- The **Integrity Monitor** page recalculates the net balances of every user based strictly on the cryptographic chain (where sending money to yourself nets exactly 0).
- It compares the Blockchain's mathematical truth against the raw `bank.db` state. When the logic flaw prints money, the database (e.g., 10,485,760 zoobars) fundamentally contradicts the ledger (10 zoobars), and the system flags a **CRITICAL TAMPERING DETECTED** alert.

---

## 4. Custom Files Created

| File | Purpose |
|------|---------|
| `zoobar/integrity.py` | The core Blockchain logic (hashing, chaining, and auditing). |
| `zoobar/integrity_view.py` | The Flask route serving the Integrity dashboard. |
| `zoobar/templates/integrity.html` | The UI for the dashboard, highlighting discrepancies in RED. |
| `launch_hack.py` | The Python exploit that fires the Path Traversal Zero-Day and spawns a reverse shell. |
| `print_money.py` | The post-exploitation script run inside the shell to exponentially print money via the `777` socket. |
| `reset_lab.sh` | A utility script to wipe the databases, restart the server, and ensure a clean environment. |

---

## 5. Step-by-Step Demonstration Guide

**Step 1: Clean the Environment**
Stop all stuck servers and reset the databases with the correct permissions:
```bash
./reset_lab.sh
```

**Step 2: Start the Target Server**
```bash
sudo ZOOBAR_BLOCKCHAIN=1 ./zookld 8080 &
```

**Step 3: Setup the Attacker Listener**
Open a new terminal window to catch the reverse shell:
```bash
nc -lvnp 4444
```

**Step 4: Launch the Zero-Day Exploit**
Fire the Path Traversal exploit to get a shell inside the server:
```bash
./launch_hack.py
```
*(Look at your Netcat terminal—you now have a shell as `zooksvc`!)*

**Step 5: The Master Hack (Money Printer)**
Inside your Netcat reverse shell (`$`), run the exponential money printer script. This connects to the internal sockets and exploits the Aliasing flaw:
```bash
python3 print_money.py
```
**CRITICAL:** As soon as it finishes, type `exit` in the Netcat shell to unfreeze the web server!

**Step 6: The Reveal**
1. Go to the Zoobar web application in your browser (`http://localhost:8080`).
2. Log in with Username: `hacker`, Password: `12`.
3. Notice your massive balance (over 10 Million zoobars).
4. Click on **Integrity Monitor** in the navigation bar.
5. The system will detect the mathematical discrepancy between the cryptographic ledger and the raw database, proving the Zero-Trust architecture works!
