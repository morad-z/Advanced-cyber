from sqlalchemy import *
from sqlalchemy.orm import *
from sqlalchemy.ext.declarative import declarative_base
import os
import hashlib

IntegrityBase = declarative_base()

class HashRecord(IntegrityBase):
    __tablename__ = "hash_chain"
    transfer_id = Column(Integer, primary_key=True)
    hash = Column(String(64))
    prev_hash = Column(String(64))

def integrity_setup():
    thisdir = os.path.dirname(os.path.abspath(__file__))
    dbdir = os.path.join(thisdir, "db", "integrity")
    if not os.path.exists(dbdir):
        os.makedirs(dbdir)

    dbfile = os.path.join(dbdir, "integrity.db")
    engine = create_engine('sqlite:///%s' % dbfile, isolation_level='SERIALIZABLE')
    IntegrityBase.metadata.create_all(engine)
    session = sessionmaker(bind=engine)
    
    # Initialize genesis records if empty
    s = session()
    if s.query(HashRecord).count() == 0:
        # Create a dummy genesis block
        genesis = HashRecord(transfer_id=0, hash="GENESIS_BLOCK", prev_hash="NONE")
        s.add(genesis)
        s.commit()
    
    return s

TOGGLE_PATH = "/tmp/blockchain_enabled"

def is_blockchain_enabled():
    return os.path.exists(TOGGLE_PATH) or os.environ.get('ZOOBAR_BLOCKCHAIN') == '1'

def toggle_blockchain(enable):
    if enable:
        with open(TOGGLE_PATH, "w") as f:
            f.write("1")
    else:
        if os.path.exists(TOGGLE_PATH):
            os.remove(TOGGLE_PATH)

def compute_hash(prev_hash, sender, recipient, amount, timestamp):
    data = f"{prev_hash}{sender}{recipient}{amount}{timestamp}"
    return hashlib.sha256(data.encode()).hexdigest()

def record_transfer(transfer_id, sender, recipient, amount, timestamp):
    if not is_blockchain_enabled():
        return

    session = integrity_setup()
    last_record = session.query(HashRecord).order_by(HashRecord.transfer_id.desc()).first()
    prev_hash = last_record.hash if last_record else "GENESIS_BLOCK"
    new_hash = compute_hash(prev_hash, sender, recipient, amount, timestamp)
    
    record = HashRecord(transfer_id=transfer_id, hash=new_hash, prev_hash=prev_hash)
    session.add(record)
    session.commit()

def get_integrity_report():
    if not is_blockchain_enabled():
        return False, ["⚠️ Blockchain is currently OFFLINE. Security auditing is paused."]

    from zoodb import bank_setup, transfer_setup, Bank, Transfer
    
    bank_session = bank_setup()
    transfer_session = transfer_setup()
    integrity_session = integrity_setup()
    
    issues = []
    transfers = transfer_session.query(Transfer).order_by(Transfer.id.asc()).all()
    current_prev_hash = "GENESIS_BLOCK"
    
    for t in transfers:
        record = integrity_session.query(HashRecord).filter(HashRecord.transfer_id == t.id).first()
        if not record:
            issues.append(f"Transfer #{t.id}: Missing integrity record (Blockchain bypass detected)")
            continue
        
        recomputed = compute_hash(record.prev_hash, t.sender, t.recipient, t.amount, t.time)
        if recomputed != record.hash:
            issues.append(f"Transfer #{t.id}: Hash mismatch (Transaction data tampered)")
        
        if record.prev_hash != current_prev_hash:
            issues.append(f"Transfer #{t.id}: Chain break (History deletion detected)")
            
        current_prev_hash = record.hash

    expected_balances = {}
    all_users = bank_session.query(Bank).all()
    for u in all_users:
        expected_balances[u.username] = 10  # Initial sign-up bonus is always 10
        
    for t in transfers:
        # Subtract from sender, add to recipient
        expected_balances[t.sender] = expected_balances.get(t.sender, 10) - t.amount
        expected_balances[t.recipient] = expected_balances.get(t.recipient, 10) + t.amount

    for user_obj in all_users:
        user = user_obj.username
        expected = expected_balances.get(user, 10)
        actual = user_obj.zoobars
        if actual != expected:
            issues.append(f"User '{user}': Balance mismatch! Expected {expected}, found {actual}. (Direct DB Tampering)")

    if not issues:
        return True, ["All records match the cryptographic ledger."]
    else:
        return False, issues

if __name__ == "__main__":
    from zoodb import bank_setup, transfer_setup, Bank, Transfer # Ensure imports for manual run
    success, msgs = get_integrity_report()
    for m in msgs:
        print(m)
    exit(0 if success else 1)
