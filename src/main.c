#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 9090
#define BUFFER_SIZE 1024

int main()
{
	int serverSocket;
	// AF_INET is ipv4 and SOCK_STREAM is for TCP,
	// SOCK_DGRAM is for UDP
	if ( ( serverSocket = socket( AF_INET, SOCK_STREAM, 0 ) ) < 0 ) {
		perror( "Could not get Server Socket file descriptor" );
		return -1;
	}

	struct sockaddr_in serverAddr;
	serverAddr.sin_family = AF_INET;				// ipv4
	serverAddr.sin_addr.s_addr = INADDR_ANY;	// set it to any address; only one
															// bcs we're doing localhost only
	serverAddr.sin_port = htons( PORT );

	if ( bind( serverSocket, (struct sockaddr*)&serverAddr, sizeof( serverAddr ) ) < 0 ) {
		perror( "Could not bind to server socket and address" );
		return -1;
	}

	if ( listen( serverSocket, 5 ) < 0 ) {
		perror( "Could not listen on server socket and ip" );
		return -1;
	}
	printf( "listening on port %d\n", PORT );

	while ( 1 ) {
		struct sockaddr_in clientAddr;
		socklen_t clientLen = sizeof( clientAddr );
		int* clientSocket = malloc( sizeof( int ) );

		if ( ( *clientSocket = accept( serverSocket, (struct sockaddr*)&clientAddr, &clientLen ) ) <
			  0 ) {
			perror( "Could not accept client" );
			continue;
		}
		puts( "Client connected\n" );
		close( *clientSocket );
		puts( "Client disconnected\n" );
		free( clientSocket );
	}
	close( serverSocket );

	return 0;
}
