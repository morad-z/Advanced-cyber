#!/bin/bash
echo "[*] Stopping servers..."
sudo killall -9 zookld zookd zooksvc python3 2>/dev/null || true
sudo pkill -f "zook" 2>/dev/null || true

echo "[*] Deleting old databases..."
sudo rm -rf zoobar/db/integrity/ zoobar/db/bank/ zoobar/db/transfer/ zoobar/db/person/ zoobar/db/cred/

echo "[*] Initializing fresh databases..."
python3 zoobar/zoodb.py init-person
python3 zoobar/zoodb.py init-cred
python3 zoobar/zoodb.py init-bank
python3 zoobar/zoodb.py init-transfer
python3 zoobar/integrity.py # Initialize integrity db

echo "[*] Setting correct permissions for services..."
sudo chmod -R 777 zoobar/db/

echo "[*] Enabling Blockchain Ledger by default..."
echo "1" | sudo tee /tmp/blockchain_enabled > /dev/null
sudo chmod 777 /tmp/blockchain_enabled

echo "[*] Seeding default users (morad112 & victim_user)..."
sudo sqlite3 zoobar/db/bank/bank.db "INSERT INTO bank (username, zoobars) VALUES ('morad112', 10);"
sudo sqlite3 zoobar/db/bank/bank.db "INSERT INTO bank (username, zoobars) VALUES ('victim_user', 10);"
sudo sqlite3 zoobar/db/person/person.db "INSERT INTO person (username, profile) VALUES ('morad112', 'My Profile');"
sudo sqlite3 zoobar/db/person/person.db "INSERT INTO person (username, profile) VALUES ('victim_user', 'Victim Profile');"

echo "[+] Lab is reset! Databases are fresh."
echo "[+] Start the server manually with: sudo ZOOBAR_BLOCKCHAIN=1 ./zookld 8080"
