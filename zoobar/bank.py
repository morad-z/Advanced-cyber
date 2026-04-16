from zoodb import *
from debug import *

import time

def transfer(sender, recipient, zoobars):
    bankdb = bank_setup()
    sender_account = bankdb.query(Bank).get(sender)
    recipient_account = bankdb.query(Bank).get(recipient)

    if not recipient_account:
        raise ValueError("Recipient does not exist")

    if os.getenv("ZOOBAR_FIX_ALIASING") == "1":
        if sender == recipient:
            raise ValueError("Sender and recipient cannot be the same")

    sender_balance = sender_account.zoobars - zoobars
    recipient_balance = recipient_account.zoobars + zoobars

    if sender_balance < 0 or recipient_balance < 0:
        raise ValueError()

    sender_account.zoobars = sender_balance
    recipient_account.zoobars = recipient_balance
    bankdb.commit()

    transfer = Transfer()
    transfer.sender = sender
    transfer.recipient = recipient
    transfer.amount = zoobars
    transfer.time = time.asctime()

    transferdb = transfer_setup()
    transferdb.add(transfer)
    transferdb.commit()

    try:
        from integrity import record_transfer
        record_transfer(transfer.id, sender, recipient, zoobars, transfer.time)
    except Exception:
        pass

def balance(username):
    db = bank_setup()
    account = db.query(Bank).get(username)
    if not account:
        return None
    return account.zoobars

def create_account(username):
    db = bank_setup()
    new_account = Bank()
    new_account.username = username
    db.add(new_account)
    db.commit()

def get_log(username):
    db = transfer_setup()
    l = db.query(Transfer).filter(or_(Transfer.sender==username,
                                      Transfer.recipient==username))
    r = []
    for t in l:
       r.append({'time': t.time,
                 'sender': t.sender ,
                 'recipient': t.recipient,
                 'amount': t.amount })
    return r
