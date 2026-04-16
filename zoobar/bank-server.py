#!/usr/bin/env python3

import rpclib
import sys
import bank
import auth_client
from debug import *

class BankRpcServer(rpclib.RpcServer):
    def rpc_transfer(self, sender, recipient, zoobars, token):
        if token is None:
            raise ValueError("Invalid token")
        (username, token_val) = token.rsplit("#", 1)
        if not auth_client.check_token(username, token_val):
            raise ValueError("Invalid token")
        return bank.transfer(sender, recipient, zoobars)

    def rpc_balance(self, username):
        return bank.balance(username)

    def rpc_get_log(self, username):
        return bank.get_log(username)

    def rpc_create_account(self, username):
        return bank.create_account(username)

(_, dummy_zookld_fd, sockpath) = sys.argv

s = BankRpcServer()
s.run_sockpath_fork(sockpath)