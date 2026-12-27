--TEST--
A dialed session exchanges messages with a listener on both channels
--EXTENSIONS--
nethernet
--FILE--
<?php
$runtime = new BetterAltay\Nethernet\Runtime();
$runtime->spawn(function () use ($runtime) {
    $listener = $runtime->listen(['endpoint' => '127.0.0.1:0', 'sessionAddress' => '127.0.0.1:0',
                                  'downloadServiceKeys' => false]);
    $runtime->spawn(function () use ($listener) {
        $session = $listener->accept();
        while (($message = $session->receive($channel)) !== null) {
            $session->send(strrev($message), $channel);
        }
        echo "server saw the close, reason ", $session->closeReason()->name, "\n";
    });
    $session = $runtime->dial($listener->endpointAddress());
    var_dump($session->isOpen(), ctype_digit($listener->networkId()));
    var_dump($listener->lanAddress(), $session->form(), $session->closeReason());
    $session->send('abc');
    var_dump($session->receive($channel), $channel);
    $session->send('unreliable', BetterAltay\Nethernet\MessageChannel::Unreliable);
    var_dump($session->receive($channel), $channel);
    var_dump($session->metrics()['messagesSent']);
    $session->close();
    var_dump($session->receive());
    $runtime->sleep(200);
    $listener->close();
    var_dump($listener->accept());
    var_dump($session->closeReason(), $session->form(), $listener->networkId(), $listener->endpointAddress());
});
$runtime->run();
echo "done\n";
?>
--EXPECT--
bool(true)
bool(true)
string(0) ""
enum(BetterAltay\Nethernet\SignalingForm::Endpoint)
NULL
string(3) "cba"
enum(BetterAltay\Nethernet\MessageChannel::Reliable)
string(10) "elbailernu"
enum(BetterAltay\Nethernet\MessageChannel::Unreliable)
int(2)
NULL
server saw the close, reason Remote
NULL
enum(BetterAltay\Nethernet\CloseReason::Local)
enum(BetterAltay\Nethernet\SignalingForm::Endpoint)
string(0) ""
string(0) ""
done
