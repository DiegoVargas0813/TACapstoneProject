import socket
import struct


def send_message(payload):
    # Encode the payload using binary-2 framing.
    body = payload.encode("ascii")
    frame = struct.pack(">H", len(body)) + body

    with socket.create_connection(("127.0.0.1", 8500), timeout=5) as client:
        client.sendall(frame)

        # Read the response header and payload.
        header = read_exact(client, 2)
        length = struct.unpack(">H", header)[0]
        response = read_exact(client, length)

        return response.decode("ascii")


def read_exact(client, length):
    data = b""

    while len(data) < length:
        chunk = client.recv(length - len(data))

        if not chunk:
            raise ConnectionError("Connection closed")

        data += chunk

    return data


# Authorization request containing DE13 and DE14.
# DE13: December 9
# DE14: January 2000 (expired)
payload = (
    "0100"
    "000C000000000000"
    "1209"
    "0001"
)

print("Request: ", payload)
print("Response:", send_message(payload))