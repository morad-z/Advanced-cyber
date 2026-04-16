from flask import render_template, request
from login import requirelogin
from debug import catch_err
import integrity

@catch_err
@requirelogin
def integrity_view():
    if request.method == 'POST':
        if 'toggle' in request.form:
            current = integrity.is_blockchain_enabled()
            integrity.toggle_blockchain(not current)
    
    enabled = integrity.is_blockchain_enabled()
    success, messages = integrity.get_integrity_report()
    
    return render_template('integrity.html', 
                           enabled=enabled, 
                           success=success, 
                           messages=messages)
