<?php

/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

use BetterAltay\Nethernet\Runtime;

/** Doubles of the services an Xbox account signs in with, over HTTP and driven by the loop of the test. */
final class XboxServices{
	/** Seconds the tokens are valid. */
	public int $lifetime = 86400;
	/** Whether refresh tokens are refused from now on. */
	public bool $refusesRefresh = false;
	private string $url;
	/** @var resource */
	private $server;
	/** @var array<int, array{resource, string}> */
	private array $clients = [];
	private int $polls = 0;

	public function __construct(private Runtime $runtime){
		$this->server = stream_socket_server("tcp://127.0.0.1:0");
		stream_set_blocking($this->server, false);
		$this->url = "http://" . stream_socket_get_name($this->server, false);
	}

	/** @return array<string, string> The option "endpoints" of signInXbox(). */
	public function endpoints() : array{
		return [
			"liveDeviceCode" => "$this->url/code", "liveToken" => "$this->url/token",
			"deviceAuthenticate" => "$this->url/device", "sisuAuthorize" => "$this->url/sisu",
			"xstsAuthorize" => "$this->url/xsts", "playfab" => "$this->url/playfab", "discovery" => "$this->url/discovery"
		];
	}

	/** Runs the runtime and the services until no Fiber waits or the seconds pass. */
	public function run(float $seconds) : void{
		$end = microtime(true) + $seconds;
		while($this->runtime->isActive() && microtime(true) < $end){
			$this->runtime->poll(5);
			$this->serve();
		}
	}

	private function serve() : void{
		while(($client = @stream_socket_accept($this->server, 0)) !== false){
			stream_set_blocking($client, false);
			$this->clients[(int) $client] = [$client, ""];
		}
		foreach($this->clients as $id => [$client, $request]){
			$request .= $data = (string) fread($client, 65536);
			$this->clients[$id][1] = $request;
			if($data === "" && feof($client)){
				unset($this->clients[$id]);
				continue;
			}
			$end = strpos($request, "\r\n\r\n");
			if($end === false){
				continue;
			}
			$size = preg_match('/^content-length: *(\d+)/mi', $request, $match) === 1 ? (int) $match[1] : 0;
			$body = substr($request, $end + 4);
			if(strlen($body) < $size){
				continue;
			}
			[$status, $answer] = $this->answer(explode(" ", $request, 3)[1], $body);
			$json = json_encode($answer, JSON_UNESCAPED_SLASHES);
			fwrite($client, "HTTP/1.1 $status Status\r\nContent-Type: application/json\r\nDate: " . gmdate("D, d M Y H:i:s") .
				" GMT\r\nConnection: close\r\nContent-Length: " . strlen($json) . "\r\n\r\n$json");
			unset($this->clients[$id]);
		}
	}

	/** @return array{int, array<string, mixed>} */
	private function answer(string $path, string $body) : array{
		$until = gmdate("Y-m-d\\TH:i:s\\Z", time() + $this->lifetime);
		$token = fn(string $token) => ["Token" => $token, "NotAfter" => $until, "DisplayClaims" => [
			"xui" => [["uhs" => "hash", "xid" => "2535400000000001", "gtg" => "Steve"]]
		]];
		$tokens = ["access_token" => "access", "refresh_token" => "refresh" . ++$this->polls, "expires_in" => $this->lifetime];
		return match($path){
			"/code" => [200, ["device_code" => "device", "user_code" => "ABCD-1234",
				"verification_uri" => "https://www.microsoft.com/link", "interval" => 1, "expires_in" => 900]],
			"/token" => $this->refusesRefresh && str_contains($body, "grant_type=refresh_token") ||
				str_contains($body, "refresh_token=revoked") ? [400, ["error" => "invalid_grant"]] : [200, $tokens],
			"/device" => [200, ["Token" => "device", "NotAfter" => "2099-01-01T00:00:00Z"]],
			"/sisu" => [200, ["UserToken" => $token("user"), "TitleToken" => $token("title"),
				"AuthorizationToken" => $token("authorization")]],
			"/xsts" => [200, $token("playfab")],
			"/discovery" => [200, ["result" => ["serviceEnvironments" => [
				"auth" => ["prod" => ["serviceUri" => "$this->url/auth", "issuer" => "$this->url/", "playFabTitleId" => "20CA2"]],
				"signaling" => ["prod" => ["serviceUri" => str_replace("http:", "ws:", $this->url)]]
			]]]],
			"/playfab/Client/LoginWithXbox" => [200, ["code" => 200, "status" => "OK",
				"data" => ["SessionTicket" => "ticket", "PlayFabId" => "id", "EntityToken" => new stdClass()]]],
			"/auth/api/v1.0/session/start" => [200, ["result" => ["authorizationHeader" => "MCToken token",
				"validUntil" => $until, "treatments" => []]]],
			default => [404, []]
		};
	}
}
