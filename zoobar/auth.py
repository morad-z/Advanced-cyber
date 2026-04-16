from zoodb import *
from debug import *
import hashlib
import random
import os
import pbkdf2

def newtoken(cred_db, cred):
    hashinput = "%s%.10f" % (cred.password, random.random())
    cred.token = hashlib.md5(hashinput.encode('utf-8')).hexdigest()
    cred_db.commit()
    return cred.token

def login(username, password):
    cred_db = cred_setup()
    cred = cred_db.query(Cred).get(username)
    if not cred:
        return None
    
    # Hash the provided password with the stored salt
    hashed_password = pbkdf2.PBKDF2(password, cred.salt).hexread(32)

    if cred.password == hashed_password:
        return newtoken(cred_db, cred)
    else:
        return None

def register(username, password):
    # Ensure the user does not already exist in either database
    person_db = person_setup()
    person = person_db.query(Person).get(username)
    if person:
        return None # User already exists

    cred_db = cred_setup()
    cred = cred_db.query(Cred).get(username)
    if cred:
        # This case should ideally not happen if the databases are consistent
        return None 

    # Create the new user in both databases
    newperson = Person()
    newperson.username = username
    person_db.add(newperson)
    person_db.commit()

    # Generate a random salt
    salt = os.urandom(8).hex()
    # Hash the password with the salt
    hashed_password = pbkdf2.PBKDF2(password, salt).hexread(32)

    newcred = Cred()
    newcred.username = username
    newcred.password = hashed_password
    newcred.salt = salt
    cred_db.add(newcred)
    cred_db.commit()
    
    return newtoken(cred_db, newcred)

def check_token(username, token):
    cred_db = cred_setup()
    cred = cred_db.query(Cred).get(username)
    if cred and cred.token == token:
        return True
    else:
        return False
    

