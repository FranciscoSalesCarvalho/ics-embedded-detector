import serial
import socket
import threading
import time

SERIAL_PORT = "/dev/tty.usbmodem21403"
BAUD_RATE   = 115200
TCP_HOST    = "0.0.0.0"
TCP_PORT    = 8888

def handle_client(conn, ser):
    print("Cliente Node-RED conectado")
    buffer = ""
    try:
        while True:
            raw = ser.read(ser.in_waiting or 1)
            if raw:
                buffer += raw.decode("utf-8", errors="ignore")
                while "\n" in buffer:
                    line, buffer = buffer.split("\n", 1)
                    line = line.strip()
                    if line:
                        try:
                            conn.sendall((line + "\n").encode())
                        except:
                            return
    except Exception as e:
        print(f"Erro: {e}")
    finally:
        conn.close()
        print("Cliente desconectado")

def main():
    ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=0.1)
    print(f"Serial aberta: {SERIAL_PORT}")

    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((TCP_HOST, TCP_PORT))
    srv.listen(1)
    print(f"Aguardando Node-RED em TCP :{TCP_PORT}...")

    while True:
        conn, addr = srv.accept()
        t = threading.Thread(target=handle_client, args=(conn, ser))
        t.daemon = True
        t.start()

if __name__ == "__main__":
    main()